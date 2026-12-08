using Foca.Core;
using Foca.Helpers;
using Foca.Pages;
using Foca.Services;
using Foca.Settings;
using System;
using System.Diagnostics;
using System.IO;
using System.Text.Json;
using System.Threading;
using System.Threading.Tasks;

namespace Foca.IPC;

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

    public async Task SavePatch(SettingsPatch patch)
    {
        SettingsSync.Apply(ServiceLocator.Settings, patch);

        await SettingsManager.SaveAsync(
            ServiceLocator.Settings,
            Foca.Core.Paths.GetSettingsFile());
    }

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

    public async Task<bool> SaveAndSendPatch(SettingsPatch patch)
    {
        try
        {
            await SavePatch(patch);
        }
        catch (IOException ex)
        {
            Log.Error("Failed to save settings: ", ex);
            return false;
        }
        catch (UnauthorizedAccessException ex)
        {
            Log.Error("No permission to save settings: ", ex);
            return false;
        }

        return await SendPatch(patch);
    }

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

    public Task<bool> ReapplyOverlaySettingsAsync()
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

    public Task<bool> TryLaunchOverlay(CancellationToken ct = default)
    {
        string? exe = FindSiblingExe("Foca.Overlay", "Foca.Overlay.exe");
        if (exe is null)
        {
            Log.Error("Overlay exe not found.");
            return Task.FromResult(false);
        }

        var process = Process.Start(new ProcessStartInfo
        {
            FileName = exe,
            WorkingDirectory = Path.GetDirectoryName(exe)!,
            UseShellExecute = false
        });

        return Task.FromResult(process != null);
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

    //public Task<bool> TryLaunchOverlay(CancellationToken ct = default)
    //{
    //    var process = Process.Start(new ProcessStartInfo
    //    {
    //        FileName = @"C:\Dev\Foca\Foca.Overlay\x64\Debug\Foca.Overlay.exe",
    //        WorkingDirectory = @"C:\Dev\Foca\Foca.Overlay\x64\Debug",
    //        Arguments = "",
    //        UseShellExecute = false
    //    });

    //    return Task.FromResult(process != null);
    //}

    /// <summary>Asks the overlay to close, the same way the Ctrl+Alt+Q hotkey does.</summary>
    public Task<bool> TryStopOverlay(CancellationToken ct = default)
        => _connection.TryCallAsync("overlay.close");

    public Task<bool> TryPingAsync(CancellationToken ct = default)
        => _connection.PingAsync(ct);

    /// <summary>The connection is maintained automatically; this just reports its current state.</summary>
    public Task<bool> TryConnectAsync() => Task.FromResult(_connection.IsConnected);

    public ValueTask DisposeAsync() => _connection.DisposeAsync();
}
