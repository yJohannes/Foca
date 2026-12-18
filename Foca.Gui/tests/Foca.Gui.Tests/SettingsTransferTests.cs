using System;
using System.IO;
using System.Threading.Tasks;
using Foca.Core;
using Foca.Services;
using Foca.Settings;
using Xunit;

namespace Foca.Gui.Tests;

public sealed class SettingsTransferTests : IAsyncLifetime
{
    private readonly SettingsTransferService _transfer = new();
    private readonly string _folder = Directory.CreateTempSubdirectory("FocaTest").FullName;

    private string BackupFile => Path.Combine(_folder, "backup.json");

    public async Task InitializeAsync()
    {
        ServiceLocator.Settings = new AppSettings();
        await SettingsSaver.SaveNowAsync();
    }

    public async Task DisposeAsync()
    {
        await SettingsSaver.SaveNowAsync(); // cancels a scheduled save
        Directory.Delete(_folder, recursive: true);
    }

    private static AppSettings ReadFile() => SettingsManager.LoadFromJson(File.ReadAllText(Paths.GetSettingsFile()));

    [Fact]
    public async Task Backup_can_be_restored_after_a_reset()
    {
        ServiceLocator.Settings.Overlay.OverlayOpacity = 81; // in memory only, not saved yet

        Assert.True(await _transfer.ExportAsync(BackupFile));
        _transfer.Reset();
        Assert.Equal(new OverlaySettings().OverlayOpacity, ServiceLocator.Settings.Overlay.OverlayOpacity);

        Assert.True(await _transfer.ImportAsync(BackupFile));
        Assert.Equal(81, ServiceLocator.Settings.Overlay.OverlayOpacity);
        Assert.Equal(81, ReadFile().Overlay.OverlayOpacity);
    }

    [Fact]
    public async Task Export_to_an_impossible_path_reports_failure()
        => Assert.False(await _transfer.ExportAsync(Path.Combine(_folder, "missing folder", "backup.json")));

    [Theory]
    [InlineData(true)]
    [InlineData(false)]
    public async Task Unusable_import_changes_nothing(bool fileExists)
    {
        if (fileExists)
            File.WriteAllText(BackupFile, "{\"name\":\"some other file\"}");

        var before = ServiceLocator.Settings;
        string fileBefore = File.ReadAllText(Paths.GetSettingsFile());

        Assert.False(await _transfer.ImportAsync(BackupFile));

        Assert.Same(before, ServiceLocator.Settings);
        Assert.Equal(fileBefore, File.ReadAllText(Paths.GetSettingsFile()));
    }

    [Fact]
    public async Task Import_that_cannot_be_saved_keeps_the_current_settings()
    {
        Assert.True(await _transfer.ExportAsync(BackupFile));
        var before = ServiceLocator.Settings;

        using (File.Open(Paths.GetSettingsFile(), FileMode.Open, FileAccess.Read, FileShare.None))
            Assert.False(await _transfer.ImportAsync(BackupFile));

        Assert.Same(before, ServiceLocator.Settings);
    }
}
