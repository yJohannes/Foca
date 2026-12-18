using System;
using System.Collections.Generic;
using System.IO;
using System.Text.Json;
using System.Threading.Tasks;
using Foca.Core;
using Foca.Services;
using Foca.Settings;
using Foca.ViewModels;
using Windows.System;
using Xunit;

namespace Foca.Gui.Tests;

public sealed class SystemViewModelTests : IAsyncLifetime
{
    private static readonly Hotkey CtrlX = new() { Ctrl = true, Key = VirtualKey.X };

    private readonly FakeApp _app = new();
    private readonly string _folder = Directory.CreateTempSubdirectory("FocaTest").FullName;

    private string BackupFile => Path.Combine(_folder, "backup.json");

    public async Task InitializeAsync()
    {
        ServiceLocator.Settings = new AppSettings
        {
            System = new SystemSettings { Language = "fi-FI", Theme = Mode.Dark }
        };
        await SettingsSaver.SaveNowAsync();
    }

    public async Task DisposeAsync()
    {
        await SettingsSaver.SaveNowAsync(); // cancels a scheduled save
        Directory.Delete(_folder, recursive: true);
    }

    private SystemViewModel Create() => new(
        () => ServiceLocator.Settings.System, _app, new SettingsTransferService(), _app, _app, _app, _app);

    [Fact]
    public async Task Shows_the_settings_without_changing_anything()
    {
        _app.Startup = new StartupState(IsEnabled: true, CanChange: true);
        var viewModel = Create();
        Assert.False(viewModel.CanChangeLaunchOnStartup); // not known yet

        await viewModel.LoadStartupStateAsync();

        Assert.Equal(new HotkeySettings().Quit, viewModel.QuitHotkey);
        Assert.Equal(new HotkeySettings().ToggleOverlay, viewModel.ToggleOverlayHotkey);
        Assert.Equal("fi-FI", viewModel.Language);
        Assert.Equal(Mode.Dark, viewModel.Theme);
        Assert.True(viewModel.LaunchOnStartup);
        Assert.True(viewModel.CanChangeLaunchOnStartup);
        Assert.Empty(_app.Calls);
    }

    [Fact]
    public void Each_hotkey_is_saved_and_cleared_separately()
    {
        var viewModel = Create();

        viewModel.QuitHotkey = CtrlX;
        viewModel.ToggleOverlayHotkey = null;

        Assert.Equal(
        [
            """patch {"hotkeys":{"quit":{"ctrl":true,"shift":false,"alt":false,"win":false,"key":88}}}""",
            """patch {"hotkeys":{"toggle_overlay":null}}"""
        ], _app.Calls);
    }

    [Fact]
    public void Theme_is_shown_and_saved()
    {
        Create().Theme = Mode.Light;

        Assert.Equal(["theme Light", """patch {"theme":"light"}"""], _app.Calls);
    }

    [Fact]
    public void Language_choice_is_saved_as_chosen()
    {
        var viewModel = Create();

        viewModel.Language = "system";
        viewModel.Language = null; // a list without a selected item is not a choice

        Assert.Equal([$"language {AppLanguage.Resolve("system")}", """patch {"language":"system"}"""], _app.Calls);
    }

    // Windows refuses to enable it if the user turned it off in Startup Apps.
    [Theory]
    [InlineData(true)]
    [InlineData(false)]
    public async Task Launch_on_startup_shows_what_Windows_allowed(bool allowed)
    {
        _app.Startup = new StartupState(IsEnabled: false, CanChange: true);
        _app.AllowStartup = allowed;
        var viewModel = Create();
        await viewModel.LoadStartupStateAsync();

        viewModel.LaunchOnStartup = true;

        Assert.Equal(allowed, viewModel.LaunchOnStartup);
        Assert.True(viewModel.CanChangeLaunchOnStartup);
        Assert.Equal(["startup True", $$"""patch {"launch_on_startup":{{(allowed ? "true" : "false")}}}"""], _app.Calls);
    }

    [Fact]
    public async Task Export_reset_and_import_update_everything()
    {
        var viewModel = Create();
        viewModel.QuitHotkey = CtrlX;
        ServiceLocator.Settings.System.Hotkeys.Quit = CtrlX; // the fake writer doesn't do it
        _app.PickedFile = BackupFile;

        await viewModel.ExportCommand.ExecuteAsync(null);
        _app.Calls.Clear();
        await viewModel.ResetCommand.ExecuteAsync(null);

        Assert.Equal(new HotkeySettings().Quit, viewModel.QuitHotkey);
        Assert.Equal("en-US", viewModel.Language);
        Assert.Equal(["theme System", "language en-US", "reapply"], _app.Calls);

        _app.Calls.Clear();
        await viewModel.ImportCommand.ExecuteAsync(null);

        Assert.Equal(CtrlX, viewModel.QuitHotkey);
        Assert.Equal(["theme Dark", "language fi-FI", "reapply"], _app.Calls);
    }

    [Fact]
    public async Task Failed_import_and_export_show_an_error_and_cancelling_does_nothing()
    {
        var viewModel = Create();

        await viewModel.ImportCommand.ExecuteAsync(null);
        await viewModel.ExportCommand.ExecuteAsync(null);
        Assert.Empty(_app.Calls);

        _app.PickedFile = Path.Combine(_folder, "missing folder", "backup.json");
        await viewModel.ImportCommand.ExecuteAsync(null);
        await viewModel.ExportCommand.ExecuteAsync(null);

        Assert.Equal(["error /SystemPage/ImportFailedTitle", "error /SystemPage/ExportFailedTitle"], _app.Calls);
    }

    /// <summary>Records everything the view model asks the rest of the app to do.</summary>
    private sealed class FakeApp : ISettingsWriter, IStartupService, IDialogService, ILocalizationService, IThemeService
    {
        private static readonly JsonSerializerOptions Compact = new(JsonOptions.Options) { WriteIndented = false };

        public List<string> Calls { get; } = [];
        public StartupState Startup { get; set; } = new(false, false);
        public bool AllowStartup { get; set; }
        public string? PickedFile { get; set; }

        private Task<bool> Record(string call)
        {
            Calls.Add(call);
            return Task.FromResult(true);
        }

        public Task<bool> SaveAndSendSystemPatch(Action<SystemSettingsPatch> patch)
        {
            var system = new SystemSettingsPatch();
            patch(system);
            return Record("patch " + JsonSerializer.Serialize(system, Compact));
        }

        public Task<bool> SaveAndSendOverlayPatch(Action<OverlaySettingsPatch> patch) => throw new NotSupportedException();
        public Task<bool> ReapplySettingsAsync() => Record("reapply");

        public Task<StartupState> GetStateAsync() => Task.FromResult(Startup);

        public Task<StartupState> SetEnabledAsync(bool enable)
        {
            Record($"startup {enable}");
            Startup = Startup with { IsEnabled = enable && AllowStartup };
            return GetStateAsync();
        }

        public Task ShowErrorAsync(string title, string message) => Record("error " + title);
        public Task<string?> PickSaveFileAsync(string suggestedName, string typeName, string extension) => Task.FromResult(PickedFile);
        public Task<string?> PickOpenFileAsync(string extension) => Task.FromResult(PickedFile);

        public string GetLocalizedString(string key) => key;
        public Task SetLanguageAsync(string language) => Record("language " + language);

        public void SetTheme(Mode theme) => Record("theme " + theme);
    }
}
