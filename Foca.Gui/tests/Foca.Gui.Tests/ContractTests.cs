using System;
using System.Collections.Generic;
using System.IO;
using System.IO.Pipes;
using System.Linq;
using System.Runtime.CompilerServices;
using System.Text;
using System.Text.Json;
using System.Text.Json.Nodes;
using System.Threading.Tasks;
using Foca.Ipc;
using Foca.Settings;
using Xunit;

namespace Foca.Gui.Tests;

/// <summary>
/// Compares the app with the sample JSON in Foca.Contract, which the overlay's tests read too.
/// So if these and the overlay's tests pass, the two programs understand each other.
/// </summary>
public class ContractTests
{
    private static readonly JsonNode Defaults = Contract.Read("settings.default.json");
    private static readonly JsonNode Custom = Contract.Read("settings.custom.json");

    private static JsonNode ToJson<T>(T value) => JsonSerializer.SerializeToNode(value, JsonOptions.Options)!;

    private static T FromJson<T>(JsonNode json) => json.Deserialize<T>(JsonOptions.Options)!;

    private static void AssertSame(JsonNode? expected, JsonNode? actual)
        => Assert.True(JsonNode.DeepEquals(expected, actual), $"Expected: {expected}\nActual: {actual}");

    [Fact]
    public void Default_settings_match()
    {
        AssertSame(Defaults, ToJson(new AppSettings()));
    }

    [Fact]
    public void Every_setting_is_read_and_written()
    {
        AssertSame(Custom, ToJson(FromJson<AppSettings>(Custom)));
    }

    // Otherwise a setting that is never read would go unnoticed, in the overlay's tests as well.
    [Fact]
    public void Custom_settings_contain_no_defaults()
    {
        static void Check(JsonNode? custom, JsonNode? standard, string path)
        {
            // A hotkey is one value, even though it has several parts.
            if (standard is JsonObject section && !section.ContainsKey("key"))
            {
                foreach (var (name, value) in section)
                {
                    Assert.True(custom!.AsObject().ContainsKey(name), $"{path}/{name} is missing");
                    Check(custom[name], value, $"{path}/{name}");
                }
            }
            else
            {
                Assert.False(JsonNode.DeepEquals(custom, standard), $"{path} is the default");
            }
        }

        Check(Custom, Defaults, "");
    }

    [Fact]
    public void Patches_have_the_same_format_as_the_settings()
    {
        // The version is the only value that a patch can't change.
        var expected = Custom.DeepClone();
        expected.AsObject().Remove("version");

        // A property missing from a patch class would be dropped here. Reading turns a null
        // hotkey into "unchanged", but the app only writes patches, so set the hotkeys directly.
        var patch = FromJson<SettingsPatch>(expected);
        patch.System!.Hotkeys = HotkeySettingsPatch.Everything(FromJson<AppSettings>(Custom).System.Hotkeys);
        AssertSame(expected, ToJson(patch));

        var settings = SettingsSync.Apply(new AppSettings { Version = FromJson<AppSettings>(Custom).Version }, patch);
        AssertSame(Custom, ToJson(settings));
    }

    [Fact]
    public void Everything_has_every_setting_the_overlay_uses()
    {
        var everything = ToJson(SettingsPatch.Everything(FromJson<AppSettings>(Custom)));

        AssertSame(Custom["overlay"], everything["overlay"]);
        AssertSame(Custom["system"]!["hotkeys"], everything["system"]!["hotkeys"]);
        AssertSame(Custom["system"]!["language"], everything["system"]!["language"]);
    }

    [Fact]
    public void Options_match()
    {
        var options = Contract.Read("settings.options.json");

        static IEnumerable<string> Names<T>() where T : struct, Enum
            => Enum.GetValues<T>().Select(value => ToJson(value).GetValue<string>()).Order();

        static IEnumerable<string> Listed(JsonNode? list)
            => list!.AsArray().Select(value => value!.GetValue<string>()).Order();

        Assert.Equal(Listed(options["backdrop_material"]), Names<BackdropMaterial>());
        Assert.Equal(Listed(options["theme"]), Names<Mode>());
    }

    [Fact]
    public async Task Every_method_is_called_as_agreed()
    {
        var rpc = Contract.Read("rpc.json");
        await using var test = new TestSettings();
        await using var overlay = new ScriptedOverlay(rpc["requests"]!.AsArray());

        var connection = new OverlayConnection(overlay.PipeName);
        var layers = new LayerStateService(connection);
        await using var controller = new OverlayController(connection, test.Service);
        connection.Start();

        // Connecting already calls layers.get.
        await Until(() => layers.Current is not null);
        Assert.Equal(5, layers.Current!.Rev);
        Assert.Equal(30, layers.Current.FocusedWindowHwnd);
        Assert.Equal(8u, layers.Current.FocusedLayerId);
        Assert.Equal([7u, 8u], layers.Current.Layers.Select(layer => layer.Id));
        Assert.Equal([10L, 20L], layers.Current.Layers[0].Windows);

        Assert.True(await connection.PingAsync());
        test.Service.UpdateOverlay(o => o.OverlayOpacity = 7);
        Assert.Null(await controller.MoveWindowToNewLayerAsync(1234));
        Assert.True(await controller.MoveWindowToLayerAsync(1234, 7));
        Assert.True(await controller.BreakLayerAsync(7));
        Assert.True(controller.IsDimming);
        Assert.True(await controller.SetDimmingAsync(false));
        Assert.True(await controller.TryStopOverlay());

        static string Call(JsonNode? call) => $"{call!["method"]} {(call["params"] ?? new JsonArray()).ToJsonString()}";
        var expected = rpc["requests"]!.AsArray().Select(Call).Order().ToList();

        await Until(() => overlay.Calls.Count(call => call["method"]!.GetValue<string>() == "settings.apply") > 0);
        Assert.Equal(expected, overlay.Calls.Select(Call).Distinct().Order());

        // A new notification needs its own check.
        var notifications = rpc["notifications"]!.AsArray();
        Assert.Equal(3, notifications.Count);

        await overlay.SendAsync(notifications[0]!);
        await Until(() => layers.Current?.Rev == 6);
        Assert.Equal(0, layers.Current.FocusedWindowHwnd);
        Assert.Null(layers.Current.FocusedLayerId);
        Assert.Empty(layers.Current.Layers);

        var quit = new TaskCompletionSource();
        controller.QuitRequested += quit.SetResult;
        await overlay.SendAsync(notifications[1]!);
        await quit.Task.WaitAsync(TimeSpan.FromSeconds(5));

        await overlay.SendAsync(notifications[2]!);
        await Until(() => !controller.IsDimming);
    }

    private static async Task Until(Func<bool> condition)
    {
        for (int i = 0; i < 200 && !condition(); i++) await Task.Delay(25);
        Assert.True(condition());
    }

    /// <summary>Records every call exactly as it was sent, and answers as rpc.json says.</summary>
    private sealed class ScriptedOverlay : IAsyncDisposable
    {
        private readonly JsonArray _requests;
        private readonly NamedPipeServerStream _pipe;
        private readonly List<JsonNode> _calls = [];
        private readonly Task _loop;

        public ScriptedOverlay(JsonArray requests)
        {
            _requests = requests;
            _pipe = new(PipeName, PipeDirection.InOut, 1, PipeTransmissionMode.Byte, PipeOptions.Asynchronous);
            _loop = RunAsync();
        }

        public string PipeName { get; } = "FocaTest-" + Guid.NewGuid();

        public List<JsonNode> Calls { get { lock (_calls) return [.. _calls]; } }

        public async ValueTask DisposeAsync()
        {
            await _pipe.DisposeAsync();
            try { await _loop; } catch (Exception) { /* the pipe was closed */ }
        }

        public async Task SendAsync(JsonNode message)
        {
            var copy = message.DeepClone();
            copy["jsonrpc"] = "2.0";

            byte[] body = Encoding.UTF8.GetBytes(copy.ToJsonString());
            byte[] header = Encoding.ASCII.GetBytes($"Content-Length: {body.Length}\r\n\r\n");
            await _pipe.WriteAsync((byte[])[.. header, .. body]);
        }

        private async Task RunAsync()
        {
            await _pipe.WaitForConnectionAsync();

            while (true)
            {
                var call = await ReadAsync();

                // StreamJsonRpc's own messages, such as $/cancelRequest.
                string method = call["method"]!.GetValue<string>();
                if (method.StartsWith('$'))
                    continue;

                lock (_calls) _calls.Add(call);

                var request = _requests.FirstOrDefault(r => r!["method"]!.GetValue<string>() == method);
                await SendAsync(request is null
                    ? new JsonObject { ["id"] = call["id"]?.DeepClone(), ["error"] = new JsonObject { ["code"] = -32601, ["message"] = method } }
                    : new JsonObject { ["id"] = call["id"]?.DeepClone(), ["result"] = request["result"]?.DeepClone() });
            }
        }

        private async Task<JsonNode> ReadAsync()
        {
            var header = new StringBuilder();
            var one = new byte[1];

            while (!header.ToString().EndsWith("\r\n\r\n"))
            {
                await _pipe.ReadExactlyAsync(one);
                header.Append((char)one[0]);
            }

            string length = header.ToString().Split("\r\n").Single(line => line.StartsWith("Content-Length:"));
            var body = new byte[int.Parse(length.Split(':')[1])];
            await _pipe.ReadExactlyAsync(body);
            return JsonNode.Parse(body)!;
        }
    }
}

/// <summary>Reads the samples in Foca.Contract.</summary>
internal static class Contract
{
    private static readonly string Repo = FindRepo();

    public static JsonNode Read(string file)
        => JsonNode.Parse(File.ReadAllText(Path.Combine(Repo, "Foca.Contract", file)))!;

    private static string FindRepo([CallerFilePath] string thisFile = "")
        => Path.GetFullPath(Path.Combine(Path.GetDirectoryName(thisFile)!, "..", "..", ".."));
}
