using System;
using System.Diagnostics;
using System.IO;
using System.Text.Json;
using System.Threading;
using System.Threading.Tasks;

using Foca.Core;
using Foca.Helpers;
using Foca.Services;
using Foca.Settings;

namespace Foca.Ipc;

/// <summary>
/// What the rest of the GUI calls. Thin typed wrappers around JSON-RPC methods on <see cref="OverlayConnection"/>.
///
/// Methods exposed by the overlay (all positional params):
///   ping()                              -> "pong"
///   overlay.close()                     -> true
///   settings.apply(patch)               -> true/false
///   layers.get()                        -> LayerSnapshot
///   layers.moveWindow(hwnd, layerId)    -> true/false
///   layers.newLayer(hwnd)               -> true/false
///   layers.breakLayer(layerId)          -> true/false
/// Pushed by the overlay (notification):
///   layers.changed(LayerSnapshot)
/// </summary>
public sealed class OverlayController : IAsyncDisposable
{
    private readonly OverlayConnection _connection;

    public OverlayController(OverlayConnection connection)
    {
        _connection = connection;
    }

    public bool IsConnected => _connection.IsConnected;

    public event Action<bool>? ConnectionChanged
    {
        add => _connection.ConnectionChanged += value;
        remove => _connection.ConnectionChanged -= value;
    }

    // ------------------------------------------------------------------
    // Settings
    // ------------------------------------------------------------------

    public Task<bool> SendPatch(SettingsPatch patch)
    {
        // Serialize with your own options so the overlay sees exactly the JSON it saw before.
        JsonElement payload = JsonSerializer.SerializeToElement(patch, JsonOptions.Options);
        return _connection.TryCallAsync("settings.apply", payload);
    }

    public async Task<bool> SendOverlayPatch(Action<OverlaySettingsPatch> configure)
    {
        var overlay = new OverlaySettingsPatch();
        configure(overlay);

        return await SendPatch(new SettingsPatch { Overlay = overlay });
    }

    /// <summary>
    /// Applies the patch, sends it to the overlay right away and schedules a save.
    /// Does nothing if the patch changes nothing, e.g. when a page fills in its controls.
    /// Returns false if the overlay didn't receive the change.
    /// </summary>
    public async Task<bool> SaveAndSendPatch(SettingsPatch patch)
    {
        var settings = ServiceLocator.Settings;

        string before = JsonSerializer.Serialize(settings, JsonOptions.Options);
        SettingsSync.Apply(settings, patch);

        if (JsonSerializer.Serialize(settings, JsonOptions.Options) == before)
            return true;

        SettingsSaver.Schedule();
        return await SendPatch(patch);
    }

    // Both hotkey pickers can briefly overlap, so count instead of using a flag.
    private int _hotkeySuspensions;

    public bool HotkeysSuspended => _hotkeySuspensions > 0;

    /// <summary>
    /// Makes the overlay release its hotkeys, so they can be pressed in a hotkey picker.
    /// The settings aren't changed. Every call needs a matching <see cref="ResumeHotkeysAsync"/>.
    /// </summary>
    public Task SuspendHotkeysAsync()
        => ++_hotkeySuspensions == 1 ? SendHotkeys(new HotkeySettings
        {
            Quit = null,
            ToggleOverlay = null,
            ToggleClickThrough = null
        }) : Task.CompletedTask;

    /// <summary>Gives the overlay the hotkeys in the settings again. Does nothing if they aren't suspended.</summary>
    public Task ResumeHotkeysAsync()
    {
        if (_hotkeySuspensions == 0 || --_hotkeySuspensions > 0)
            return Task.CompletedTask;

        return SendHotkeys(ServiceLocator.Settings.System.Hotkeys);
    }

    private Task<bool> SendHotkeys(HotkeySettings hotkeys)
        => SendPatch(new SettingsPatch { System = new SystemSettingsPatch { Hotkeys = ToPatch(hotkeys) } });

    private static HotkeySettingsPatch ToPatch(HotkeySettings hotkeys) => new()
    {
        Quit = new Optional<Hotkey?>(hotkeys.Quit),
        ToggleOverlay = new Optional<Hotkey?>(hotkeys.ToggleOverlay),
        ToggleClickThrough = new Optional<Hotkey?>(hotkeys.ToggleClickThrough)
    };

    public async Task<bool> SaveAndSendOverlayPatch(Action<OverlaySettingsPatch> patch)
    {
        var overlay = new OverlaySettingsPatch();
        patch(overlay);

        return await SaveAndSendPatch(new SettingsPatch { Overlay = overlay });
    }

    public async Task<bool> SaveAndSendSystemPatch(Action<SystemSettingsPatch> patch)
    {
        var s = new SystemSettingsPatch();
        patch(s);

        return await SaveAndSendPatch(new SettingsPatch { System = s });
    }

    /// <summary>Sends everything the overlay uses, after the settings were replaced as a whole.</summary>
    public Task<bool> ReapplySettingsAsync()
    {
        var s = ServiceLocator.Settings.Overlay;

        return SendPatch(new SettingsPatch
        {
            Overlay = new OverlaySettingsPatch
            {
                BackdropMaterial = s.BackdropMaterial,
                AcrylicOpacity = (byte)s.AcrylicOpacity,
                OverlayOpacity = (byte)s.OverlayOpacity,
                Theme = s.Theme,
                DarkModeColor = s.DarkModeColor,
                LightModeColor = s.LightModeColor,
                ClickThrough = s.ClickThrough
            },
            System = new SystemSettingsPatch
            {
                Hotkeys = ToPatch(ServiceLocator.Settings.System.Hotkeys)
            }
        });
    }

    // ------------------------------------------------------------------
    // Layers
    // ------------------------------------------------------------------

    public Task<bool> MoveWindowToLayerAsync(long hwnd, uint layerId)
        => _connection.TryCallAsync("layers.move_window", hwnd, layerId);

    public async Task<uint?> MoveWindowToNewLayerAsync(long hwnd)
    {
        try { return await _connection.InvokeAsync<uint?>("layers.new_layer", hwnd); }
        catch (Exception ex) { Debug.WriteLine($"MoveWindowToNewLayerAsync failed: {ex.Message}"); return null; }
    }

    public Task<bool> BreakLayerAsync(uint layerId)
        => _connection.TryCallAsync("layers.break_layer", null, layerId);

    /// <summary>Pull the current layers. Normally you don't need this: LayerStateService does it on connect.</summary>
    public Task<LayerSnapshot> RequestLayersAsync()
        => _connection.InvokeAsync<LayerSnapshot>("layers.get");

    // ------------------------------------------------------------------
    // Process / connection
    // ------------------------------------------------------------------

    public async Task<bool> TryLaunchOverlay(CancellationToken ct = default)
    {
        string? exe = FindSiblingExe("Foca.Overlay", "Foca.Overlay.exe");
        if (exe is null)
        {
            Log.Error("Overlay exe not found.");
            return false;
        }

        // The overlay reads the settings file when it starts.
        try { await SettingsSaver.SaveNowAsync(); }
        catch (Exception) { /* logged by SettingsManager; launch with the last saved settings */ }

        var process = Process.Start(new ProcessStartInfo
        {
            FileName = exe,
            WorkingDirectory = Path.GetDirectoryName(exe)!,
            UseShellExecute = false
        });

        return process != null;
    }

    private static string? FindSiblingExe(string folderName, string exeName)
    {
        if (RuntimeHelper.IsPackaged)
        {
            // Package layout: AppX\Foca.Gui\ and AppX\Foca.Overlay\ are siblings.
            string packaged = Path.GetFullPath(
                Path.Combine(AppContext.BaseDirectory, "..", folderName, exeName));
            return File.Exists(packaged) ? packaged : null;
        }

        // Dev: walk up to the solution root, then into the sibling project's output.
#if DEBUG
        const string config = "Debug";
#else
    const string config = "Release";
#endif
        for (var dir = new DirectoryInfo(AppContext.BaseDirectory); dir != null; dir = dir.Parent)
        {
            if (File.Exists(Path.Combine(dir.FullName, "Foca.slnx")))
            {
                string dev = Path.Combine(dir.FullName, folderName, "x64", config, exeName);
                return File.Exists(dev) ? dev : null;
            }
        }
        return null;
    }

    /// <summary>Asks the overlay to close, the same way the Ctrl+Alt+Q hotkey does.</summary>
    public Task<bool> TryStopOverlay(CancellationToken ct = default)
        => _connection.TryCallAsync("overlay.close");

    /// <summary>The connection is maintained automatically; this just reports its current state.</summary>
    public Task<bool> TryConnectAsync() => Task.FromResult(_connection.IsConnected);

    public ValueTask DisposeAsync() => _connection.DisposeAsync();
}
