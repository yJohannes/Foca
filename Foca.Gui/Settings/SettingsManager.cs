using Foca.Core;
using Foca.Settings;
using System;
using System.IO;
using System.Text.Json;
using System.Threading.Tasks;

public static class SettingsManager
{
    public static async Task SaveAsync(Settings settings, string path)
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

    public static async Task<Settings> LoadAsync(string path)
    {
        Log.Info($"Loading settings from '{path}'.");
        string json = "";

        try
        {
            json = await File.ReadAllTextAsync(path);
        }
        catch (FileNotFoundException)
        {
            Log.Info($"Settings file coulnd't be found from '{path}'. Using default settings.");
            return new Settings();
        }
        catch (Exception ex)
        {
            Log.Error($"Failed to load settings from '{path}'.", ex);
            throw;
        }

        try
        {
            var s = JsonSerializer.Deserialize<Settings>(
                    json,
                    JsonOptions.Options);

            if (s is null)
            {
                Log.Error($"Deserialization returned null for settings file '{path}'.");
                throw new InvalidDataException(
                    $"Settings file '{path}' contains invalid data.");
            }

            Log.Info($"Settings loaded successfully from '{path}'.");

            return s;
        }
        catch (Exception ex)
        {
            Log.Error($"Invalid JSON in settings file '{path}'. Using default settings.", ex);
            return new Settings();
        }

    }

}