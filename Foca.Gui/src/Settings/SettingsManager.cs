using Foca.Core;
using Foca.Settings;
using System;
using System.IO;
using System.Text.Json;
using System.Threading;
using System.Threading.Tasks;

public static class SettingsManager
{
    // Only one write at a time: overlapping writes to the same file throw.
    private static readonly SemaphoreSlim SaveLock = new(1, 1);

    public static async Task SaveAsync(AppSettings settings, string path)
    {
        await SaveLock.WaitAsync();

        Log.Info($"Saving settings to '{path}'.");

        try
        {
            string? directory = Path.GetDirectoryName(path);

            if (!string.IsNullOrEmpty(directory))
                Directory.CreateDirectory(directory);

            var json = JsonSerializer.Serialize(
                settings,
                Foca.Settings.JsonOptions.Options);

            // Write to a temporary file first, so a crash can't leave a half-written settings file.
            string tempPath = path + ".tmp";
            await File.WriteAllTextAsync(tempPath, json);
            File.Move(tempPath, path, overwrite: true);

            Log.Info($"Settings saved successfully to '{path}'.");
        }
        catch (Exception ex)
        {
            Log.Error($"Failed to save settings to '{path}'.", ex);
            throw;
        }
        finally
        {
            SaveLock.Release();
        }
    }


    public static async Task<AppSettings> LoadAsync(string path)
    {
        Log.Info($"Loading settings from '{path}'.");

        string json;

        try
        {
            json = await File.ReadAllTextAsync(path);
        }
        catch (Exception ex)
        {
            Log.Error(
                $"Settings file couldn't be read from '{path}'. Using default settings.",
                ex);

            return new AppSettings();
        }

        return LoadFromJson(json);
    }

    public static AppSettings LoadFromJson(string json)
    {
        try
        {
            var settings = JsonSerializer.Deserialize<AppSettings>(
                json,
                JsonOptions.Options);

            if (settings is null)
            {
                throw new InvalidDataException(
                    "Deserialization returned null for settings JSON.");
            }

            Log.Info("Settings loaded successfully from JSON.");

            return settings;
        }
        catch (Exception ex)
        {
            Log.Error(
                "Invalid JSON in settings. Using default settings.",
                ex);

            return new AppSettings();
        }
    }

    /// <summary>
    /// Strict parsing for files the user picks. Returns null instead of falling back to
    /// defaults, so a wrong or damaged file can't replace the current settings.
    /// </summary>
    public static AppSettings? TryParseImport(string json)
    {
        try
        {
            // Every property has a default, so any JSON object would deserialize.
            // Require the main sections to be sure this really is a settings file.
            using (var document = JsonDocument.Parse(json))
            {
                var root = document.RootElement;

                if (root.ValueKind != JsonValueKind.Object ||
                    !root.TryGetProperty("overlay", out _) ||
                    !root.TryGetProperty("system", out _))
                {
                    throw new InvalidDataException("Not a Foca settings file.");
                }
            }

            var settings = JsonSerializer.Deserialize<AppSettings>(json, JsonOptions.Options);

            // An explicit null in the file overrides the property defaults.
            if (settings is not { Overlay: not null, System.Hotkeys: not null, Window: not null })
                throw new InvalidDataException("A settings section is null.");

            // Throws if a color is missing or malformed; OverlayPage can't open with one.
            _ = ColorHelper.ColorFromHex(settings.Overlay.LightModeColor);
            _ = ColorHelper.ColorFromHex(settings.Overlay.DarkModeColor);

            return settings;
        }
        catch (Exception ex)
        {
            Log.Error("Imported settings were rejected.", ex);
            return null;
        }
    }
}
