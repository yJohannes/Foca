using System;
using System.Collections.Generic;
using System.IO;
using System.Text.Json;
using System.Threading.Tasks;
using Foca.Services;
using Foca.Settings;
using Foca.ViewModels;
using Windows.System;
using Xunit;

namespace Foca.Gui.Tests;

public sealed class SystemViewModelTests : IAsyncLifetime
{
    private static readonly Hotkey CtrlX = new() { Ctrl = true, Key = VirtualKey.X };
    private static readonly JsonSerializerOptions Compact = new(JsonOptions.Options) { WriteIndented = false };

    private readonly FakeApp _app = new();
    private readonly TestSettings _test = new(new AppSettings
    {
        System = new SystemSettings { Language = "fi-FI", Theme = Mode.Dark }
    });

    private string BackupFile => Path.Combine(_test.Folder, "backup.json");

    // Recorded in the same list as the other calls, because the order matters.
    public SystemViewModelTests() => _test.Service.Changed += patch => _app.Calls.Add(
        patch.Overlay is null ? "patch " + JsonSerializer.Serialize(patch.System, Compact) : "everything");

    public Task InitializeAsync() => Task.CompletedTask;

    public async Task DisposeAsync() => await _test.DisposeAsync();

    private SystemViewModel Create() => new(_test.Service, _app, _app, _app, _app);

    [Fact]
    public async Task Shows_the_settings_without_changing_anything()
    {
        _app.Startup = new StartupState(IsEnabled: true, CanChange: true);
        var viewModel = Create();
        Assert.False(viewModel.CanChangeLaunchOnStartup); // not known yet

        await viewModel.LoadStartupStateAsync();

        Assert.Equal(new HotkeySettings().Quit, viewModel.QuitHotkey);
        Assert.Equal(new HotkeySettings().ToggleOverlay, viewModel.ToggleOverlayHotkey);
        Assert.Null(viewModel.ToggleLayerHotkey);
        Assert.Equal("fi-FI", viewModel.Language);
        Assert.Equal(Mode.Dark, viewModel.Theme);
        Assert.True(viewModel.ShowGettingStarted);
        Assert.True(viewModel.StartDimmingOnOpen);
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
        viewModel.ToggleLayerHotkey = CtrlX;

        Assert.Equal(
        [
            """patch {"hotkeys":{"quit":{"ctrl":true,"shift":false,"alt":false,"win":false,"key":88}}}""",
            """patch {"hotkeys":{"toggle_overlay":null}}""",
            """patch {"hotkeys":{"toggle_layer":{"ctrl":true,"shift":false,"alt":false,"win":false,"key":88}}}"""
        ], _app.Calls);
    }

    [Fact]
    public void Theme_is_shown_and_saved()
    {
        Create().Theme = Mode.Light;

        Assert.Equal(["theme Light", """patch {"theme":"light"}"""], _app.Calls);
    }

    [Fact]
    public void Hiding_the_guide_is_saved()
    {
        Create().ShowGettingStarted = false;

        Assert.Equal(["""patch {"show_getting_started":false}"""], _app.Calls);
    }

    [Fact]
    public void Not_starting_the_dimming_on_open_is_saved()
    {
        Create().StartDimmingOnOpen = false;

        Assert.Equal(["""patch {"start_dimming_on_open":false}"""], _app.Calls);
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
        Assert.Equal(allowed ? ["startup True", """patch {"launch_on_startup":true}"""] : ["startup True"], _app.Calls);
    }

    [Fact]
    public async Task Export_reset_and_import_update_everything()
    {
        var viewModel = Create();
        viewModel.QuitHotkey = CtrlX;
        _app.PickedFile = BackupFile;

        await viewModel.ExportCommand.ExecuteAsync(null);
        _app.Calls.Clear();
        _app.Confirms = true;
        await viewModel.ResetCommand.ExecuteAsync(null);

        Assert.Equal(new HotkeySettings().Quit, viewModel.QuitHotkey);
        Assert.Equal("en-US", viewModel.Language);
        Assert.Equal(["confirm /SystemPage/ResetConfirmTitle", "everything", "theme System", "language en-US"], _app.Calls);

        _app.Calls.Clear();
        await viewModel.ImportCommand.ExecuteAsync(null);

        Assert.Equal(CtrlX, viewModel.QuitHotkey);
        Assert.Equal(["everything", "theme Dark", "language fi-FI"], _app.Calls);
    }

    [Fact]
    public async Task Cancelling_a_reset_changes_nothing()
    {
        var viewModel = Create();

        await viewModel.ResetCommand.ExecuteAsync(null);

        Assert.Equal("fi-FI", viewModel.Language);
        Assert.Equal(["confirm /SystemPage/ResetConfirmTitle"], _app.Calls);
    }

    [Fact]
    public async Task Failed_import_and_export_show_an_error_and_cancelling_does_nothing()
    {
        var viewModel = Create();

        await viewModel.ImportCommand.ExecuteAsync(null);
        await viewModel.ExportCommand.ExecuteAsync(null);
        Assert.Empty(_app.Calls);

        _app.PickedFile = Path.Combine(_test.Folder, "missing folder", "backup.json");
        await viewModel.ImportCommand.ExecuteAsync(null);
        await viewModel.ExportCommand.ExecuteAsync(null);

        Assert.Equal(["error /SystemPage/ImportFailedTitle", "error /SystemPage/ExportFailedTitle"], _app.Calls);
    }

    /// <summary>Records everything the view model asks the rest of the app to do.</summary>
    private sealed class FakeApp : IStartupService, IDialogService, ILocalizationService, IThemeService
    {
        public List<string> Calls { get; } = [];
        public StartupState Startup { get; set; } = new(false, false);
        public bool AllowStartup { get; set; }
        public string? PickedFile { get; set; }
        public bool Confirms { get; set; }

        private Task<bool> Record(string call)
        {
            Calls.Add(call);
            return Task.FromResult(true);
        }

        public Task<StartupState> GetStateAsync() => Task.FromResult(Startup);

        public Task<StartupState> SetEnabledAsync(bool enable)
        {
            Record($"startup {enable}");
            Startup = Startup with { IsEnabled = enable && AllowStartup };
            return GetStateAsync();
        }

        public Task ShowErrorAsync(string title, string message) => Record("error " + title);

        public Task<bool> ConfirmAsync(string title, string message, string confirmText)
        {
            Record("confirm " + title);
            return Task.FromResult(Confirms);
        }

        public Task<string?> PickSaveFileAsync(string suggestedName, string typeName, string extension) => Task.FromResult(PickedFile);
        public Task<string?> PickOpenFileAsync(string extension) => Task.FromResult(PickedFile);

        public string GetLocalizedString(string key) => key;
        public Task SetLanguageAsync(string language) => Record("language " + language);

        public void SetTheme(Mode theme) => Record("theme " + theme);
    }
}
