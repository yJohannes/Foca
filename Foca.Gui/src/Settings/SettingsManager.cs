using Foca.Core;
using Foca.Settings;
using System;
using System.IO;
using System.Text.Json;
using System.Threading.Tasks;

public static class SettingsManager
{
    public static async Task SaveAsync(AppSettings settings, string path)
    {
        Log.Info($"Saving settings to '{path}'.");

        try
        {
            string? directory = Path.GetDirectoryName(path);

            if (!string.IsNullOrEmpty(directory))
                Directory.CreateDirectory(directory);

            var json = JsonSerializer.Serialize(
                settings,
                Foca.Settings.JsonOptions.Options);

            await File.WriteAllTextAsync(path, json);

            Log.Info($"Settings saved successfully to '{path}'.");
        }
        catch (Exception ex)
        {
            Log.Error($"Failed to save settings to '{path}'.", ex);
            throw;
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
}
