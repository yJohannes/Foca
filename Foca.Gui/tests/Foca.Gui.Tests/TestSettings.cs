using System;
using System.IO;
using System.Threading.Tasks;
using Foca.Settings;

namespace Foca.Gui.Tests;

/// <summary>Settings in a temporary folder, which is deleted afterwards.</summary>
public sealed class TestSettings : IAsyncDisposable
{
    /// <summary>Comfortably longer than the save delay.</summary>
    public static readonly TimeSpan AfterSaveDelay = TimeSpan.FromMilliseconds(1200);

    public TestSettings(AppSettings? settings = null) => Service = new SettingsService(File, settings ?? new AppSettings());

    public string Folder { get; } = Directory.CreateTempSubdirectory("FocaTest").FullName;

    public string File => Path.Combine(Folder, "settings.json");

    public SettingsService Service { get; }

    public AppSettings ReadFile() => SettingsFile.LoadFromJson(System.IO.File.ReadAllText(File));

    public async ValueTask DisposeAsync()
    {
        await Service.SaveNowAsync(); // cancels a scheduled save
        Directory.Delete(Folder, recursive: true);
    }
}
