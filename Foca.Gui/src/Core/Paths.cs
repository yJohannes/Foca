using System;
using System.IO;

namespace Foca.Core;

public static class Paths
{
    public static string GetExecutableDirectory()
    {
        return AppContext.BaseDirectory;
    }

    public static string GetLocalAppDataPath()
    {
        return Environment.GetFolderPath(
            Environment.SpecialFolder.LocalApplicationData);
    }

    /// <summary>The folder for everything the app stores.</summary>
    public static string GetDataDirectory()
    {
        return Path.Combine(GetLocalAppDataPath(), "Foca");
    }

    public static string GetLogDirectory()
    {
        return Path.Combine(GetDataDirectory(), "Logs");
    }

    public static string GetLogFile()
    {
        return Path.Combine(GetLogDirectory(), "Foca.Gui.log");
    }

    public static string GetSettingsDirectory()
    {
        return Path.Combine(GetDataDirectory(), "Settings");
    }

    public static string GetSettingsFile()
    {
        return Path.Combine(GetSettingsDirectory(), "settings.json");
    }
}