using Foca.Core;
using Foca.Pages;
using Foca.Services;
using Foca.Settings;
using System;
using System.Diagnostics;
using System.IO;
using System.Text.Json;
using System.Text.Json.Serialization;
using System.Threading;
using System.Threading.Tasks;


namespace Foca.IPC;

/// <summary>
/// The class your WinUI code (view models, code-behind) should actually
/// call. Wraps the pipe client and ConfigDelta plumbing behind one
/// parameter-per-call method for the common cases, plus <see cref="UpdateAsync"/>
/// as a general escape hatch for batching several changes into a single
/// round trip (e.g. when the user drags several sliders in a settings panel
/// and you want one message instead of five).
/// </summary>
public sealed class OverlayController : IAsyncDisposable
{
    private readonly OverlayPipeClient _pipeClient;

    public OverlayController(string pipeName)
    {
        _pipeClient = new OverlayPipeClient(pipeName);
    }

    public async Task SavePatch(SettingsPatch patch)
    {
        SettingsSync.Apply(ServiceLocator.Settings, patch);

        await SettingsManager.SaveAsync(
            ServiceLocator.Settings,
            Foca.Core.Paths.GetSettingsFile());
    }

    public async Task<bool> SendPatch(SettingsPatch patch)
    {
        if (!await ServiceLocator.OverlayController.TryPingAsync())
            return false;

        string json = JsonSerializer.Serialize(
            patch,
            JsonOptions.Options);

        return await _pipeClient.TrySendAsync(json);

    }

    public async Task<bool> SendOverlayPatch(Action<OverlaySettingsPatch> configure)
    {
        var overlay = new OverlaySettingsPatch();
        configure(overlay);

        return await SendPatch(new SettingsPatch
        {
            Overlay = overlay
        });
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

        return await SaveAndSendPatch(new SettingsPatch
        {
            Overlay = overlay
        });
    }

    public async Task<bool> SaveAndSendSystemPatch(Action<SystemSettingsPatch> patch)
    {
        var s = new SystemSettingsPatch();
        patch(s);

        return await SaveAndSendPatch(new SettingsPatch
        {
            System = s
        });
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


    public Task<bool> TryLaunchOverlay(CancellationToken ct = default)
    {
        var process = Process.Start(new ProcessStartInfo
        {
            FileName = @"C:\Dev\Foca.Overlay\x64\Debug\Foca.Overlay.exe",
            WorkingDirectory = @"C:\Dev\Foca.Overlay\x64\Debug",
            Arguments = "",
            UseShellExecute = false
        });

        if (process == null)
            return Task.FromResult(false);
        else
            return Task.FromResult(true);
    }

    public async Task<bool> TryStopOverlay(CancellationToken ct = default)
    {
        try
        {
            return (await CloseOverlayAsync(ct)) == "OK";
        }
        catch (TimeoutException)
        {
            // Overlay is hung.
            Debug.WriteLine("TryStopOverlay: Overlay is hung.");
            return false;
        }
        catch (IOException)
        {
            // Overlay isn't running or disconnected.
            Debug.WriteLine("TryStopOverlay: Overlay isn't running or disconnected.");
            return false;
        }
    }

    public async Task<string> PingAsync(CancellationToken ct = default)
    {
        return await _pipeClient.SendAsync("PING", ct);
    }

    public async Task<bool> TryPingAsync(CancellationToken ct = default)
    {
        try
        {
            return await PingAsync(ct) == "PONG";
        }
        catch (TimeoutException ex)
        {
            Debug.WriteLine("TryPingAsync: TimeoutException.");
            Debug.WriteLine(ex.ToString());
            return false;
        }
        catch (IOException ex)
        {
            Debug.WriteLine("TryPingAsync: IOException.");
            Debug.WriteLine(ex.ToString());
            return false;
        }
    }

    public async Task<bool> TryConnectAsync()
    {
        return await _pipeClient.TryConnectAsync();
    }

    /// <summary>
    /// Asks the overlay to close, the same way the Ctrl+Alt+Q hotkey does.
    /// </summary>
    public Task<string> CloseOverlayAsync(CancellationToken ct = default)
    {
        return _pipeClient.SendAsync("CLOSE", ct);
    }
    /// <summary>
    /// General-purpose batch update: mutate whichever fields on the
    /// delta you need inside <paramref name="configure"/> and everything
    /// gets sent as a single pipe message. All the single-parameter methods
    /// above are thin wrappers around this.
    /// 
    /// Throws InvalidOperationException 
    /// </summary>
    //public Task<bool> TryUpdateAsync(Action<ConfigDelta> configure, CancellationToken ct = default)
    //{
    //    var delta = new ConfigDelta();
    //    configure(delta);

    //    string message = ConfigDeltaSerializer.Serialize(delta);

    //    return _pipeClient.TrySendAsync(message, ct);
    //}

    public ValueTask DisposeAsync() => _pipeClient.DisposeAsync();
}