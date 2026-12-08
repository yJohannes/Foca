using System;
using System.IO;

namespace Foca.Core;

public static class Paths
{
    public static string GetStartupShortcutPath()
    {
        return Path.Combine(
            Environment.GetFolderPath(Environment.SpecialFolder.Startup),
            "MyApp.lnk");
    }

    public static string GetExecutableDirectory()
    {
        return AppContext.BaseDirectory;
    }

    public static string GetLocalAppDataPath()
    {
        return Environment.GetFolderPath(
            Environment.SpecialFolder.LocalApplicationData);
    }

    public static string GetLogDirectory()
    {
        return Path.Combine(GetLocalAppDataPath(), "Foca", "Logs");
    }

    public static string GetLogFile()
    {
        return Path.Combine(GetLogDirectory(), "Foca.Gui.log");
    }

    public static string GetSettingsDirectory()
    {
        return Path.Combine(GetLocalAppDataPath(), "Foca", "Settings");
    }

    public static string GetSettingsFile()
    {
        return Path.Combine(GetSettingsDirectory(), "settings.json");
    }
}