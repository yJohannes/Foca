using System;
using System.Collections.Generic;
using System.IO;
using System.IO.Pipes;
using System.Linq;
using System.Text.Json;
using System.Threading.Tasks;
using Foca.Core;
using Foca.Ipc;
using Foca.Services;
using Foca.Settings;
using StreamJsonRpc;
using Windows.System;
using Xunit;

namespace Foca.Gui.Tests;

/// <summary>Saving and sending through the real controller, with a fake overlay on a private pipe.</summary>
public sealed class SettingsSavingTests : IAsyncLifetime
{
    // Comfortably longer than the save delay.
    private static readonly TimeSpan AfterSaveDelay = TimeSpan.FromMilliseconds(1200);

    private readonly FakeOverlay _overlay = new();
    private NamedPipeServerStream _pipe = null!;
    private OverlayController _controller = null!;

    public async Task InitializeAsync()
    {
        string pipeName = "FocaTest-" + Guid.NewGuid();
        _pipe = new NamedPipeServerStream(pipeName, PipeDirection.InOut, 1, PipeTransmissionMode.Byte, PipeOptions.Asynchronous);
        var clientConnected = _pipe.WaitForConnectionAsync();

        var connection = new OverlayConnection(pipeName);
        connection.Start();
        _controller = new OverlayController(connection);

        await clientConnected.WaitAsync(TimeSpan.FromSeconds(10));
        var rpc = new JsonRpc(new HeaderDelimitedMessageHandler(_pipe, new SystemTextJsonFormatter()));
        rpc.AddLocalRpcTarget(_overlay);
        rpc.StartListening();

        for (int i = 0; i < 100 && !_controller.IsConnected; i++) await Task.Delay(50);
        Assert.True(_controller.IsConnected);

        ServiceLocator.Settings = new AppSettings();
        await SettingsSaver.SaveNowAsync();
    }

    public async Task DisposeAsync()
    {
        await SettingsSaver.SaveNowAsync(); // cancels a scheduled save, so it can't leak into the next test
        await _controller.DisposeAsync();
        await _pipe.DisposeAsync();
    }

    private static AppSettings ReadFile() => SettingsManager.LoadFromJson(File.ReadAllText(Paths.GetSettingsFile()));

    private Task<bool> SetOpacity(int value) => _controller.SaveAndSendOverlayPatch(o => o.OverlayOpacity = value);

    [Fact]
    public async Task Patch_without_changes_is_neither_saved_nor_sent()
    {
        var written = File.GetLastWriteTimeUtc(Paths.GetSettingsFile());

        Assert.True(await SetOpacity(ServiceLocator.Settings.Overlay.OverlayOpacity));
        await Task.Delay(AfterSaveDelay);

        Assert.Empty(_overlay.Patches);
        Assert.Equal(written, File.GetLastWriteTimeUtc(Paths.GetSettingsFile()));
    }

    [Fact]
    public async Task Dragging_sends_every_value_but_saves_only_at_the_end()
    {
        int original = ReadFile().Overlay.OverlayOpacity;
        var values = Enumerable.Range(original + 1, 40).ToList();

        foreach (int value in values)
            Assert.True(await SetOpacity(value));

        Assert.Equal(values, _overlay.Patches.Select(p =>
            p.GetProperty("overlay").GetProperty("overlay_opacity").GetInt32()));
        Assert.Equal(original, ReadFile().Overlay.OverlayOpacity);

        await Task.Delay(AfterSaveDelay);
        Assert.Equal(values[^1], ReadFile().Overlay.OverlayOpacity);
    }

    [Fact]
    public async Task Simultaneous_saves_do_not_collide()
    {
        await Task.WhenAll(Enumerable.Range(0, 200).Select(_ => SettingsSaver.SaveNowAsync()));

        Assert.False(File.Exists(Paths.GetSettingsFile() + ".tmp"));
    }

    [Fact]
    public async Task Scheduled_save_cannot_undo_an_import()
    {
        await SetOpacity(13);
        ServiceLocator.Settings = new AppSettings { Version = "imported" };
        await SettingsSaver.SaveNowAsync();
        await Task.Delay(AfterSaveDelay);

        Assert.Equal("imported", ReadFile().Version);
    }

    [Fact]
    public async Task Locked_file_does_not_stop_the_overlay_update_or_later_saves()
    {
        using (File.Open(Paths.GetSettingsFile(), FileMode.Open, FileAccess.Read, FileShare.None))
        {
            Assert.True(await SetOpacity(14));
            await Task.Delay(AfterSaveDelay);
        }

        await SettingsSaver.SaveNowAsync();
        Assert.Equal(14, ReadFile().Overlay.OverlayOpacity);
    }

    [Fact]
    public async Task Reapply_sends_the_hotkeys()
    {
        ServiceLocator.Settings.System.Hotkeys.Quit = null;

        Assert.True(await _controller.ReapplySettingsAsync());

        var hotkeys = Assert.Single(_overlay.Patches).GetProperty("system").GetProperty("hotkeys");
        Assert.Equal(JsonValueKind.Null, hotkeys.GetProperty("quit").ValueKind);
        Assert.Equal(JsonValueKind.Object, hotkeys.GetProperty("toggle_overlay").ValueKind);
    }

    private static JsonValueKind QuitKind(JsonElement patch)
        => patch.GetProperty("system").GetProperty("hotkeys").GetProperty("quit").ValueKind;

    [Fact]
    public async Task Picking_a_hotkey_releases_and_restores_them_without_touching_the_settings()
    {
        var written = File.GetLastWriteTimeUtc(Paths.GetSettingsFile());

        await _controller.SuspendHotkeysAsync();
        Assert.Equal(JsonValueKind.Null, QuitKind(Assert.Single(_overlay.Patches)));
        Assert.NotNull(ServiceLocator.Settings.System.Hotkeys.Quit);

        await _controller.ResumeHotkeysAsync();
        Assert.Equal(JsonValueKind.Object, QuitKind(_overlay.Patches[^1]));

        await Task.Delay(AfterSaveDelay);
        Assert.Equal(written, File.GetLastWriteTimeUtc(Paths.GetSettingsFile()));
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
        await _controller.SaveAndSendSystemPatch(s => s.Hotkeys = new HotkeySettingsPatch
        {
            Quit = new Optional<Hotkey?>(new Hotkey { Ctrl = true, Key = VirtualKey.X })
        });
        await _controller.ResumeHotkeysAsync();

        var hotkeys = _overlay.Patches[^1].GetProperty("system").GetProperty("hotkeys");
        Assert.Equal(88, hotkeys.GetProperty("quit").GetProperty("key").GetInt32());
        Assert.Equal(84, hotkeys.GetProperty("toggle_overlay").GetProperty("key").GetInt32());
    }

    // The Start/Stop button depends on this now that the window has no ping loop of its own.
    [Fact]
    public async Task Connection_loss_is_reported()
    {
        var lost = new TaskCompletionSource<bool>(TaskCreationOptions.RunContinuationsAsynchronously);
        _controller.ConnectionChanged += connected => lost.TrySetResult(connected);

        await _pipe.DisposeAsync();

        Assert.False(await lost.Task.WaitAsync(TimeSpan.FromSeconds(10)));
        Assert.False(_controller.IsConnected);
    }

    private sealed class FakeOverlay
    {
        public List<JsonElement> Patches { get; } = new();

        [JsonRpcMethod("ping")]
        public string Ping() => "pong";

        [JsonRpcMethod("settings.apply")]
        public bool Apply(JsonElement patch)
        {
            Patches.Add(patch.Clone());
            return true;
        }
    }
}
