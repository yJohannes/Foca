using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Threading.Tasks;
using Foca.Settings;
using Xunit;

namespace Foca.Gui.Tests;

public sealed class SettingsServiceTests : IAsyncLifetime
{
    private readonly TestSettings _test = new();
    private readonly List<SettingsPatch> _changes = [];

    private SettingsService Service => _test.Service;
    private string BackupFile => Path.Combine(_test.Folder, "backup.json");

    public async Task InitializeAsync()
    {
        await Service.SaveNowAsync();
        Service.Changed += _changes.Add;
    }

    public async Task DisposeAsync() => await _test.DisposeAsync();

    private void SetOpacity(int value) => Service.UpdateOverlay(o => o.OverlayOpacity = value);

    // ---------- Changing and saving ----------

    [Fact]
    public async Task Change_without_effect_is_neither_saved_nor_reported()
    {
        var written = File.GetLastWriteTimeUtc(_test.File);

        SetOpacity(Service.Current.Overlay.OverlayOpacity);
        await Task.Delay(TestSettings.AfterSaveDelay);

        Assert.Empty(_changes);
        Assert.Equal(written, File.GetLastWriteTimeUtc(_test.File));
    }

    [Fact]
    public async Task Dragging_reports_every_value_but_saves_only_at_the_end()
    {
        int original = Service.Current.Overlay.OverlayOpacity;
        var values = Enumerable.Range(original + 1, 40).ToList();

        foreach (int value in values)
            SetOpacity(value);

        Assert.Equal(values, _changes.Select(patch => patch.Overlay!.OverlayOpacity!.Value));
        Assert.Equal(original, _test.ReadFile().Overlay.OverlayOpacity);

        await Task.Delay(TestSettings.AfterSaveDelay);
        Assert.Equal(values[^1], _test.ReadFile().Overlay.OverlayOpacity);
    }

    [Fact]
    public async Task Simultaneous_saves_do_not_collide()
    {
        await Task.WhenAll(Enumerable.Range(0, 200).Select(_ => Service.SaveNowAsync()));

        Assert.False(File.Exists(_test.File + ".tmp"));
    }

    // Antivirus and search indexing open files for a moment.
    [Fact]
    public async Task File_that_is_briefly_in_use_is_still_saved()
    {
        Service.Current.Overlay.OverlayOpacity = 12;

        Task save;
        using (File.Open(_test.File, FileMode.Open, FileAccess.Read, FileShare.ReadWrite))
        {
            save = Service.SaveNowAsync();
            await Task.Delay(150);
        }

        await save;
        Assert.Equal(12, _test.ReadFile().Overlay.OverlayOpacity);
    }

    [Fact]
    public async Task Locked_file_does_not_stop_later_saves()
    {
        using (File.Open(_test.File, FileMode.Open, FileAccess.Read, FileShare.None))
        {
            SetOpacity(14);
            await Task.Delay(TestSettings.AfterSaveDelay);
        }

        await Service.SaveNowAsync();
        Assert.Equal(14, _test.ReadFile().Overlay.OverlayOpacity);
    }

    [Fact]
    public async Task Saved_settings_are_loaded_again()
    {
        SetOpacity(15);
        await Service.SaveNowAsync();

        Assert.Equal(15, (await SettingsService.LoadAsync(_test.File)).Current.Overlay.OverlayOpacity);
        Assert.NotNull((await SettingsService.LoadAsync(_test.File + ".missing")).Current);
    }

    // ---------- Backup, restore and reset ----------

    [Fact]
    public async Task Backup_can_be_restored_after_a_reset()
    {
        SetOpacity(81); // not in the file yet
        Assert.True(await Service.ExportAsync(BackupFile));
        _changes.Clear();

        Service.Reset();
        int defaultOpacity = new OverlaySettings().OverlayOpacity;
        Assert.Equal(defaultOpacity, Service.Current.Overlay.OverlayOpacity);

        Assert.True(await Service.ImportAsync(BackupFile));
        Assert.Equal(81, Service.Current.Overlay.OverlayOpacity);
        Assert.Equal(81, _test.ReadFile().Overlay.OverlayOpacity);

        Assert.Equal([defaultOpacity, 81], _changes.Select(patch => patch.Overlay!.OverlayOpacity!.Value));
        Assert.All(_changes, patch => Assert.NotNull(patch.System!.Hotkeys));
    }

    [Fact]
    public async Task Scheduled_save_cannot_undo_an_import()
    {
        Assert.True(await Service.ExportAsync(BackupFile));
        int exported = Service.Current.Overlay.OverlayOpacity;

        SetOpacity(13);
        Assert.True(await Service.ImportAsync(BackupFile));
        await Task.Delay(TestSettings.AfterSaveDelay);

        Assert.Equal(exported, _test.ReadFile().Overlay.OverlayOpacity);
    }

    [Fact]
    public async Task Export_to_an_impossible_path_reports_failure()
        => Assert.False(await Service.ExportAsync(Path.Combine(_test.Folder, "missing folder", "backup.json")));

    [Theory]
    [InlineData(true)]
    [InlineData(false)]
    public async Task Unusable_import_changes_nothing(bool fileExists)
    {
        if (fileExists)
            File.WriteAllText(BackupFile, "{\"name\":\"some other file\"}");

        var before = Service.Current;
        string fileBefore = File.ReadAllText(_test.File);

        Assert.False(await Service.ImportAsync(BackupFile));

        Assert.Same(before, Service.Current);
        Assert.Equal(fileBefore, File.ReadAllText(_test.File));
        Assert.Empty(_changes);
    }

    [Fact]
    public async Task Import_that_cannot_be_saved_keeps_the_current_settings()
    {
        Assert.True(await Service.ExportAsync(BackupFile));
        var before = Service.Current;

        using (File.Open(_test.File, FileMode.Open, FileAccess.Read, FileShare.None))
            Assert.False(await Service.ImportAsync(BackupFile));

        Assert.Same(before, Service.Current);
        Assert.Empty(_changes);
    }
}
