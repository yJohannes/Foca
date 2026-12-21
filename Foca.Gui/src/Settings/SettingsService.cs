using System;
using System.IO;
using System.Text.Json;
using System.Threading;
using System.Threading.Tasks;

using Foca.Core;

namespace Foca.Settings;

/// <summary>
/// The settings in use. Every change goes through here: it is saved to the file after a
/// short delay, and <see cref="Changed"/> tells others about it. Use it from the UI thread.
/// </summary>
public sealed class SettingsService
{
    private static readonly TimeSpan SaveDelay = TimeSpan.FromMilliseconds(500);

    private readonly string _path;
    private CancellationTokenSource? _pendingSave;

    public SettingsService(string path, AppSettings current)
    {
        _path = path;
        Current = current;
    }

    /// <summary>Uses the default settings if the file is missing or damaged.</summary>
    public static async Task<SettingsService> LoadAsync(string path)
        => new(path, await SettingsFile.LoadAsync(path));

    /// <summary>Every change replaces the whole object, so don't keep a reference to it.</summary>
    public AppSettings Current { get; private set; }

    /// <summary>Raised after a change with what changed, or with everything after an import or reset.</summary>
    public event Action<SettingsPatch>? Changed;

    // ------------------------------------------------------------------
    // Changing
    // ------------------------------------------------------------------

    /// <summary>Does nothing if the patch changes nothing, e.g. when a page fills in its controls.</summary>
    public void Update(SettingsPatch patch)
    {
        var updated = SettingsSync.Apply(Current, patch);

        if (JsonSerializer.Serialize(updated, JsonOptions.Options) == JsonSerializer.Serialize(Current, JsonOptions.Options))
            return;

        Current = updated;

        ScheduleSave();
        Changed?.Invoke(patch);
    }

    public void UpdateOverlay(Action<OverlaySettingsPatch> setChanges)
    {
        var overlay = new OverlaySettingsPatch();
        setChanges(overlay);
        Update(new SettingsPatch { Overlay = overlay });
    }

    public void UpdateSystem(Action<SystemSettingsPatch> setChanges)
    {
        var system = new SystemSettingsPatch();
        setChanges(system);
        Update(new SettingsPatch { System = system });
    }

    public void Reset()
    {
        Current = new AppSettings();
        ScheduleSave();
        Changed?.Invoke(SettingsPatch.Everything(Current));
    }

    // ------------------------------------------------------------------
    // Saving
    // ------------------------------------------------------------------

    /// <summary>Saves immediately, replacing any scheduled save. Throws if the file can't be written.</summary>
    public Task SaveNowAsync()
    {
        _pendingSave?.Cancel();
        return SettingsFile.SaveAsync(Current, _path);
    }

    /// <summary>Saves once nothing has changed for <see cref="SaveDelay"/>.</summary>
    private void ScheduleSave()
    {
        _pendingSave?.Cancel();
        _pendingSave = new CancellationTokenSource();
        _ = SaveAfterDelayAsync(_pendingSave.Token);
    }

    private async Task SaveAfterDelayAsync(CancellationToken token)
    {
        try
        {
            await Task.Delay(SaveDelay, token);
            await SaveNowAsync();
        }
        catch (OperationCanceledException)
        {
            // Replaced by a newer save.
        }
        catch (Exception)
        {
            // Already logged by SettingsFile. The settings are still in memory,
            // so the next change or app shutdown saves them.
        }
    }

    // ------------------------------------------------------------------
    // Backup and restore
    // ------------------------------------------------------------------

    /// <summary>Returns false, and logs why, if the file couldn't be written.</summary>
    public async Task<bool> ExportAsync(string path)
    {
        try
        {
            // The file can be slightly behind the settings in memory.
            await SaveNowAsync();

            await File.WriteAllTextAsync(path, await File.ReadAllTextAsync(_path));
            return true;
        }
        catch (Exception ex)
        {
            Log.Error("Failed to export settings", ex);
            return false;
        }
    }

    /// <summary>Returns false, logs why and keeps the current settings, if the file isn't usable.</summary>
    public async Task<bool> ImportAsync(string path)
    {
        var previous = Current;

        try
        {
            if (SettingsFile.TryParseImport(await File.ReadAllTextAsync(path)) is not { } imported)
                return false;

            // Replace the settings in memory first, so no other save can write the old ones.
            Current = imported;
            await SaveNowAsync();
        }
        catch (Exception ex)
        {
            Log.Error("Failed to import settings", ex);
            Current = previous;
            return false;
        }

        Changed?.Invoke(SettingsPatch.Everything(Current));
        return true;
    }
}
