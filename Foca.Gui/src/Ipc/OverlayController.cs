using System;
using System.Diagnostics;
using System.IO;
using System.Text.Json;
using System.Threading;
using System.Threading.Tasks;

using StreamJsonRpc;

using Foca.Core;
using Foca.Helpers;
using Foca.Settings;

namespace Foca.Ipc;

/// <summary>
/// Starts, stops and controls the overlay, and sends it every change in the settings.
/// Thin typed wrappers around JSON-RPC methods on <see cref="OverlayConnection"/>.
///
/// Methods exposed by the overlay (all positional params):
///   ping()                              -> "pong"
///   overlay.close()                     -> true
///   dimming.get()                       -> true/false
///   dimming.set(on)                     -> true/false
///   settings.apply(patch)               -> true/false
///   layers.get()                        -> LayerSnapshot
///   layers.move_window(hwnd, layerId)   -> true/false
///   layers.new_layer(hwnd)              -> layer id
///   layers.break_layer(null, layerId)   -> true/false
/// Pushed by the overlay (notifications):
///   layers.changed(LayerSnapshot)
///   dimming.changed(on)
///   app.quit()                          the user quit all of Foca from the tray icon
/// </summary>
public sealed class OverlayController : ILayerCommands, IAsyncDisposable
{
    private readonly OverlayConnection _connection;
    private readonly SettingsService _settings;

    public OverlayController(OverlayConnection connection, SettingsService settings)
    {
        _connection = connection;
        _settings = settings;
        _connection.AddTarget(new Notifications(this));
        _connection.ConnectionChanged += OnConnectionChanged;
        _settings.Changed += OnSettingsChanged;
    }

    public bool IsConnected => _connection.IsConnected;

    public event Action<bool>? ConnectionChanged
    {
        add => _connection.ConnectionChanged += value;
        remove => _connection.ConnectionChanged -= value;
    }

    /// <summary>Raised on a thread-pool thread when the user quits all of Foca from the overlay's tray icon.</summary>
    public event Action? QuitRequested;

    // Separate, because StreamJsonRpc inspects every public member of a registered target.
    private sealed class Notifications(OverlayController owner)
    {
        [JsonRpcMethod("dimming.changed")]
        public void OnDimmingChanged(bool isOn) => owner.SetIsDimming(isOn);

        [JsonRpcMethod("app.quit")]
        public void OnQuit() => owner.QuitRequested?.Invoke();
    }

    // ------------------------------------------------------------------
    // Dimming
    // ------------------------------------------------------------------

    private readonly object _dimmingGate = new();
    private bool _isDimming;
    private int _dimmingVersion;

    /// <summary>False if the overlay isn't running, or the user turned the dimming off.</summary>
    public bool IsDimming { get { lock (_dimmingGate) return _isDimming; } }

    /// <summary>Raised on a thread-pool thread when <see cref="IsDimming"/> may have changed.</summary>
    public event Action? DimmingChanged;

    /// <summary>Turns the dimming of a running overlay on or off. It keeps its layers.</summary>
    public Task<bool> SetDimmingAsync(bool isOn) => _connection.TryCallAsync("dimming.set", isOn);

    private int SetIsDimming(bool isOn)
    {
        int version;

        lock (_dimmingGate)
        {
            _isDimming = isOn;
            version = ++_dimmingVersion;
        }

        DimmingChanged?.Invoke();
        return version;
    }

    private async void OnConnectionChanged(bool connected)
    {
        // An overlay that has just started is dimming.
        int version = SetIsDimming(connected);

        if (!connected)
            return;

        try
        {
            bool isOn = await _connection.InvokeAsync<bool>("dimming.get");

            // A dimming.changed that arrived meanwhile is newer than this answer.
            lock (_dimmingGate)
            {
                if (version != _dimmingVersion || isOn == _isDimming)
                    return;

                _isDimming = isOn;
            }

            DimmingChanged?.Invoke();
        }
        catch (Exception ex)
        {
            Log.Warning($"dimming.get failed: {ex.Message}");
        }
    }

    // ------------------------------------------------------------------
    // Settings
    // ------------------------------------------------------------------

    // Not a problem if the overlay isn't running: it reads the settings file when it starts.
    private void OnSettingsChanged(SettingsPatch patch) => _ = SendPatch(patch);

    private Task<bool> SendPatch(SettingsPatch patch)
    {
        // Serialize with your own options so the overlay sees exactly the JSON it saw before.
        JsonElement payload = JsonSerializer.SerializeToElement(patch, JsonOptions.Options);
        return _connection.TryCallAsync("settings.apply", payload);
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
            ToggleLayer = null,
            ToggleClickThrough = null
        }) : Task.CompletedTask;

    /// <summary>Gives the overlay the hotkeys in the settings again. Does nothing if they aren't suspended.</summary>
    public Task ResumeHotkeysAsync()
    {
        if (_hotkeySuspensions == 0 || --_hotkeySuspensions > 0)
            return Task.CompletedTask;

        return SendHotkeys(_settings.Current.System.Hotkeys);
    }

    private Task<bool> SendHotkeys(HotkeySettings hotkeys)
        => SendPatch(new SettingsPatch { System = new SystemSettingsPatch { Hotkeys = HotkeySettingsPatch.Everything(hotkeys) } });

    // ------------------------------------------------------------------
    // Layers
    // ------------------------------------------------------------------

    public Task<bool> MoveWindowToLayerAsync(long hwnd, uint layerId)
        => _connection.TryCallAsync("layers.move_window", hwnd, layerId);

    public async Task<uint?> MoveWindowToNewLayerAsync(long hwnd)
    {
        try { return await _connection.InvokeAsync<uint?>("layers.new_layer", hwnd); }
        catch (Exception ex) { Log.Warning($"MoveWindowToNewLayerAsync failed: {ex.Message}"); return null; }
    }

    public Task<bool> BreakLayerAsync(uint layerId)
        => _connection.TryCallAsync("layers.break_layer", null, layerId);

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
        try { await _settings.SaveNowAsync(); }
        catch (Exception) { /* logged by SettingsFile; launch with the last saved settings */ }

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

    public ValueTask DisposeAsync()
    {
        _settings.Changed -= OnSettingsChanged;
        _connection.ConnectionChanged -= OnConnectionChanged;
        return _connection.DisposeAsync();
    }
}
