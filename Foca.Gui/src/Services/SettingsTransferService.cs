using System;
using System.IO;
using System.Threading.Tasks;

using Foca.Core;
using Foca.Settings;

namespace Foca.Services;

/// <summary>
/// Replaces or copies the settings as a whole. The caller shows the result and updates
/// the UI and the overlay. Failures are logged here.
/// </summary>
public sealed class SettingsTransferService
{
    /// <summary>Returns false if the file couldn't be written.</summary>
    public async Task<bool> ExportAsync(string path)
    {
        try
        {
            // The file can be slightly behind the settings in memory.
            await SettingsSaver.SaveNowAsync();

            string json = await File.ReadAllTextAsync(Paths.GetSettingsFile());
            await File.WriteAllTextAsync(path, json);
            return true;
        }
        catch (Exception ex)
        {
            Log.Error("Failed to export settings", ex);
            return false;
        }
    }

    /// <summary>Returns false, and keeps the current settings, if the file isn't usable.</summary>
    public async Task<bool> ImportAsync(string path)
    {
        var previous = ServiceLocator.Settings;

        try
        {
            string json = await File.ReadAllTextAsync(path);

            if (SettingsManager.TryParseImport(json) is not { } imported)
                return false;

            // Replace the in-memory settings first, so no other save can write the old ones.
            ServiceLocator.Settings = imported;
            await SettingsSaver.SaveNowAsync();
            return true;
        }
        catch (Exception ex)
        {
            Log.Error("Failed to import settings", ex);
            ServiceLocator.Settings = previous;
            return false;
        }
    }

    public void Reset()
    {
        ServiceLocator.Settings = new AppSettings();
        SettingsSaver.Schedule();
    }
}
