using System;
using System.Collections.Generic;
using System.IO;
using System.IO.Pipes;
using System.Linq;
using System.Text.Json;
using System.Threading.Tasks;
using Foca.Ipc;
using Foca.Settings;
using StreamJsonRpc;
using Windows.System;
using Xunit;

namespace Foca.Gui.Tests;

/// <summary>The real controller and connection, with a fake overlay on a private pipe.</summary>
public sealed class OverlayControllerTests : IAsyncLifetime
{
    private readonly TestSettings _test = new();
    private readonly FakeOverlay _overlay = new();
    private NamedPipeServerStream _pipe = null!;
    private OverlayController _controller = null!;

    private SettingsService Settings => _test.Service;

    public async Task InitializeAsync()
    {
        string pipeName = "FocaTest-" + Guid.NewGuid();
        _pipe = new NamedPipeServerStream(pipeName, PipeDirection.InOut, 1, PipeTransmissionMode.Byte, PipeOptions.Asynchronous);
        var clientConnected = _pipe.WaitForConnectionAsync();

        var connection = new OverlayConnection(pipeName);
        _controller = new OverlayController(connection, Settings);
        connection.Start();

        await clientConnected.WaitAsync(TimeSpan.FromSeconds(10));
        var rpc = new JsonRpc(new HeaderDelimitedMessageHandler(_pipe, new SystemTextJsonFormatter()));
        rpc.AddLocalRpcTarget(_overlay);
        rpc.StartListening();

        for (int i = 0; i < 100 && !_controller.IsConnected; i++) await Task.Delay(50);
        Assert.True(_controller.IsConnected);
        await Settings.SaveNowAsync();
    }

    public async Task DisposeAsync()
    {
        await _controller.DisposeAsync();
        await _pipe.DisposeAsync();
        await _test.DisposeAsync();
    }

    private static JsonElement Hotkeys(JsonElement patch) => patch.GetProperty("system").GetProperty("hotkeys");

    private static JsonValueKind QuitKind(JsonElement patch) => Hotkeys(patch).GetProperty("quit").ValueKind;

    [Fact]
    public async Task Every_change_is_sent_in_order()
    {
        var values = Enumerable.Range(Settings.Current.Overlay.OverlayOpacity + 1, 40).ToList();

        foreach (int value in values)
            Settings.UpdateOverlay(o => o.OverlayOpacity = value);

        var patches = await _overlay.WaitForPatches(values.Count);
        Assert.Equal(values, patches.Select(p => p.GetProperty("overlay").GetProperty("overlay_opacity").GetInt32()));
    }

    [Fact]
    public async Task Reset_sends_everything()
    {
        Settings.Current.System.Hotkeys.Quit = null;
        Settings.Reset();

        var patch = Assert.Single(await _overlay.WaitForPatches(1));
        Assert.Equal(JsonValueKind.Object, QuitKind(patch));
        Assert.Equal(JsonValueKind.Object, Hotkeys(patch).GetProperty("toggle_overlay").ValueKind);
        Assert.Equal(9, patch.GetProperty("overlay").EnumerateObject().Count());
    }

    [Fact]
    public async Task Picking_a_hotkey_releases_and_restores_them_without_touching_the_settings()
    {
        var written = File.GetLastWriteTimeUtc(_test.File);

        await _controller.SuspendHotkeysAsync();
        Assert.Equal(JsonValueKind.Null, QuitKind(Assert.Single(_overlay.Patches)));
        Assert.NotNull(Settings.Current.System.Hotkeys.Quit);

        await _controller.ResumeHotkeysAsync();
        Assert.Equal(JsonValueKind.Object, QuitKind(_overlay.Patches[^1]));

        await Task.Delay(TestSettings.AfterSaveDelay);
        Assert.Equal(written, File.GetLastWriteTimeUtc(_test.File));
    }

    [Fact]
    public async Task Cleared_hotkey_stays_cleared_when_they_are_restored()
    {
        Settings.Current.System.Hotkeys.Quit = null;

        await _controller.SuspendHotkeysAsync();
        await _controller.ResumeHotkeysAsync();

        Assert.Equal(JsonValueKind.Null, QuitKind(_overlay.Patches[^1]));
        Assert.Equal(JsonValueKind.Object, Hotkeys(_overlay.Patches[^1]).GetProperty("toggle_overlay").ValueKind);
    }

    [Fact]
    public async Task Hotkeys_return_only_after_the_last_picker_ends()
    {
        await _controller.SuspendHotkeysAsync();
        await _controller.SuspendHotkeysAsync();
        await _controller.ResumeHotkeysAsync();

        Assert.True(_controller.HotkeysSuspended);
        Assert.Single(_overlay.Patches);

        await _controller.ResumeHotkeysAsync();
        await _controller.ResumeHotkeysAsync(); // one too many is harmless

        Assert.False(_controller.HotkeysSuspended);
        Assert.Equal(2, _overlay.Patches.Count);
    }

    [Fact]
    public async Task Restored_hotkeys_include_the_newly_picked_one()
    {
        await _controller.SuspendHotkeysAsync();
        Settings.UpdateSystem(s => s.Hotkeys = new HotkeySettingsPatch
        {
            Quit = new Optional<Hotkey?>(new Hotkey { Ctrl = true, Key = VirtualKey.X })
        });
        await _controller.ResumeHotkeysAsync();

        var hotkeys = Hotkeys((await _overlay.WaitForPatches(3))[^1]);
        Assert.Equal(88, hotkeys.GetProperty("quit").GetProperty("key").GetInt32());
        Assert.Equal(84, hotkeys.GetProperty("toggle_overlay").GetProperty("key").GetInt32());
    }

    // The overlay can have been running, with the dimming turned off, before the app was opened.
    [Fact]
    public async Task The_state_of_the_dimming_is_asked_when_connecting()
    {
        for (int i = 0; i < 100 && _controller.IsDimming; i++) await Task.Delay(50);

        Assert.True(_controller.IsConnected);
        Assert.False(_controller.IsDimming);
    }

    // The Start/Stop button depends on this now that the window has no ping loop of its own.
    [Fact]
    public async Task Connection_loss_is_reported_and_changes_are_still_saved()
    {
        var lost = new TaskCompletionSource<bool>(TaskCreationOptions.RunContinuationsAsynchronously);
        _controller.ConnectionChanged += connected => lost.TrySetResult(connected);

        await _pipe.DisposeAsync();

        Assert.False(await lost.Task.WaitAsync(TimeSpan.FromSeconds(10)));
        Assert.False(_controller.IsConnected);
        Assert.False(_controller.IsDimming);

        Settings.UpdateOverlay(o => o.OverlayOpacity = 16);
        await Task.Delay(TestSettings.AfterSaveDelay);
        Assert.Equal(16, _test.ReadFile().Overlay.OverlayOpacity);
    }

    private sealed class FakeOverlay
    {
        private readonly List<JsonElement> _patches = [];

        public List<JsonElement> Patches { get { lock (_patches) return [.. _patches]; } }

        public async Task<List<JsonElement>> WaitForPatches(int count)
        {
            for (int i = 0; i < 100 && Patches.Count < count; i++) await Task.Delay(50);
            Assert.Equal(count, Patches.Count);
            return Patches;
        }

        [JsonRpcMethod("ping")]
        public string Ping() => "pong";

        [JsonRpcMethod("dimming.get")]
        public bool IsDimming() => false;

        [JsonRpcMethod("settings.apply")]
        public bool Apply(JsonElement patch)
        {
            lock (_patches) _patches.Add(patch.Clone());
            return true;
        }
    }
}
