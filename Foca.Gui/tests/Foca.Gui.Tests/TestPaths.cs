using System;
using System.IO;

// The settings, saver and log are static, so tests can't run in parallel.
[assembly: Xunit.CollectionBehavior(DisableTestParallelization = true)]

namespace Foca.Core;

/// <summary>Replaces the app's Paths: everything goes to a folder in the test output.</summary>
public static class Paths
{
    private static readonly string Root = Path.Combine(AppContext.BaseDirectory, "TestData");

    public static string GetDataDirectory() => Root;
    public static string GetLogDirectory() => Path.Combine(Root, "Logs");
    public static string GetLogFile() => Path.Combine(GetLogDirectory(), "Foca.Gui.log");
    public static string GetSettingsFile() => Path.Combine(Root, "Settings", "settings.json");
}
