using System;
using System.IO.Pipes;
using System.Text.Json;
using System.Threading.Tasks;
using Foca.Ipc;
using Foca.Services;
using StreamJsonRpc;
using Xunit;

namespace Foca.Gui.Tests;

/// <summary>Uses the exact JSON the overlay sends, so a renamed field on either side shows up here.</summary>
public class LayerStateTests
{
    private static JsonElement Snapshot(int rev) => JsonDocument.Parse($$"""
        {"rev":{{rev}},"focused_window_hwnd":1234,"focused_layer_id":null,"layers":[{"id":7,"windows":[1234,5678]}]}
        """).RootElement;

    [Fact]
    public async Task Loads_layers_on_connect_and_ignores_older_updates()
    {
        string pipeName = "FocaTest-" + Guid.NewGuid();
        await using var pipe = new NamedPipeServerStream(pipeName, PipeDirection.InOut, 1, PipeTransmissionMode.Byte, PipeOptions.Asynchronous);
        var clientConnected = pipe.WaitForConnectionAsync();

        await using var connection = new OverlayConnection(pipeName);
        var state = new LayerStateService(connection);
        connection.Start();

        await clientConnected.WaitAsync(TimeSpan.FromSeconds(10));
        var rpc = new JsonRpc(new HeaderDelimitedMessageHandler(pipe, new SystemTextJsonFormatter()));
        rpc.AddLocalRpcTarget(new FakeOverlay());
        rpc.StartListening();

        await WaitForRev(state, 5);
        Assert.Equal(1234, state.Current!.FocusedWindowHwnd);
        Assert.Null(state.Current.FocusedLayerId);
        var layer = Assert.Single(state.Current.Layers);
        Assert.Equal(7u, layer.Id);
        Assert.Equal(new long[] { 1234, 5678 }, layer.Windows);

        await rpc.NotifyAsync("layers.changed", Snapshot(6));
        await WaitForRev(state, 6);

        await rpc.NotifyAsync("layers.changed", Snapshot(4));
        await Task.Delay(300);
        Assert.Equal(6, state.Current.Rev);
    }

    private static async Task WaitForRev(LayerStateService state, long rev)
    {
        for (int i = 0; i < 100 && state.Current?.Rev != rev; i++) await Task.Delay(50);
        Assert.Equal(rev, state.Current?.Rev);
    }

    private sealed class FakeOverlay
    {
        [JsonRpcMethod("ping")]
        public string Ping() => "pong";

        [JsonRpcMethod("layers.get")]
        public JsonElement GetLayers() => Snapshot(5);
    }
}
