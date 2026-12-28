using System;
using System.Diagnostics;
using System.IO;
using System.Threading.Tasks;
using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using Windows.System;

using Foca.Core;
using Foca.Services;
using Foca.Settings;

namespace Foca.ViewModels;

/// <summary>Hotkeys, language, app theme, the guide on the home page, startup, and backing up the settings. Changes are saved right away.</summary>
public sealed partial class SystemViewModel : ObservableObject
{
    private readonly SettingsService _settings;
    private readonly IStartupService _startup;
    private readonly IDialogService _dialogs;
    private readonly ILocalizationService _localization;
    private readonly IThemeService _themes;

    // True while the properties are being filled in, which is not a change to save.
    private bool _isLoading;

    [ObservableProperty]
    private Hotkey? _toggleOverlayHotkey;

    [ObservableProperty]
    private Hotkey? _toggleLayerHotkey;

    [ObservableProperty]
    private Hotkey? _quitHotkey;

    // The choice itself ("system"), not the language it currently means.
    // Null if the settings have a language that isn't in the list.
    [ObservableProperty]
    private string? _language;

    [ObservableProperty]
    private Mode _theme;

    [ObservableProperty]
    private bool _showGettingStarted;

    [ObservableProperty]
    private bool _startDimmingOnOpen;

    [ObservableProperty]
    private bool _launchOnStartup;

    // False until the real state is known.
    [ObservableProperty]
    private bool _canChangeLaunchOnStartup;

    public SystemViewModel(
        SettingsService settings,
        IStartupService startup,
        IDialogService dialogs,
        ILocalizationService localization,
        IThemeService themes)
    {
        _settings = settings;
        _startup = startup;
        _dialogs = dialogs;
        _localization = localization;
        _themes = themes;

        LoadSettings();
    }

    private void LoadSettings() => Load(() =>
    {
        var settings = _settings.Current.System;

        ToggleOverlayHotkey = settings.Hotkeys.ToggleOverlay;
        ToggleLayerHotkey = settings.Hotkeys.ToggleLayer;
        QuitHotkey = settings.Hotkeys.Quit;
        Language = settings.Language;
        Theme = settings.Theme;
        ShowGettingStarted = settings.ShowGettingStarted;
        StartDimmingOnOpen = settings.StartDimmingOnOpen;
    });

    private void Load(Action setProperties)
    {
        _isLoading = true;
        try { setProperties(); }
        finally { _isLoading = false; }
    }

    // ------------------------------------------------------------------
    // Hotkeys, language and theme
    // ------------------------------------------------------------------

    partial void OnToggleOverlayHotkeyChanged(Hotkey? value)
        => Update(s => s.Hotkeys = new HotkeySettingsPatch { ToggleOverlay = new Optional<Hotkey?>(value) });

    partial void OnToggleLayerHotkeyChanged(Hotkey? value)
        => Update(s => s.Hotkeys = new HotkeySettingsPatch { ToggleLayer = new Optional<Hotkey?>(value) });

    partial void OnQuitHotkeyChanged(Hotkey? value)
        => Update(s => s.Hotkeys = new HotkeySettingsPatch { Quit = new Optional<Hotkey?>(value) });

    async partial void OnLanguageChanged(string? value)
    {
        if (_isLoading || value is null)
            return;

        await _localization.SetLanguageAsync(AppLanguage.Resolve(value));
        Update(s => s.Language = value);
    }

    partial void OnThemeChanged(Mode value)
    {
        if (_isLoading)
            return;

        _themes.SetTheme(value);
        Update(s => s.Theme = value);
    }

    partial void OnShowGettingStartedChanged(bool value) => Update(s => s.ShowGettingStarted = value);

    partial void OnStartDimmingOnOpenChanged(bool value) => Update(s => s.StartDimmingOnOpen = value);

    private void Update(Action<SystemSettingsPatch> setChanges)
    {
        if (!_isLoading)
            _settings.UpdateSystem(setChanges);
    }

    // ------------------------------------------------------------------
    // Launch on startup
    // ------------------------------------------------------------------

    /// <summary>Windows owns this setting, so it is asked each time the page opens.</summary>
    public async Task LoadStartupStateAsync() => ShowStartupState(await _startup.GetStateAsync());

    async partial void OnLaunchOnStartupChanged(bool value)
    {
        if (_isLoading)
            return;

        CanChangeLaunchOnStartup = false;

        var state = await _startup.SetEnabledAsync(value);
        ShowStartupState(state);

        Update(s => s.LaunchOnStartup = state.IsEnabled);
    }

    private void ShowStartupState(StartupState state) => Load(() =>
    {
        LaunchOnStartup = state.IsEnabled;
        CanChangeLaunchOnStartup = state.CanChange;
    });

    [RelayCommand]
    private async Task OpenStartupAppsAsync()
        => await Launcher.LaunchUriAsync(new Uri("ms-settings:startupapps"));

    // ------------------------------------------------------------------
    // Backup, restore and reset
    // ------------------------------------------------------------------

    [RelayCommand]
    private async Task ExportAsync()
    {
        string? path = await _dialogs.PickSaveFileAsync("foca-settings.json", "JSON Settings", ".json");

        if (path is null || await _settings.ExportAsync(path))
            return;

        await _dialogs.ShowErrorAsync(
            _localization.GetLocalizedString("/SystemPage/ExportFailedTitle"),
            _localization.GetLocalizedString("/SystemPage/ExportFailedMessage"));
    }

    [RelayCommand]
    private async Task ImportAsync()
    {
        string? path = await _dialogs.PickOpenFileAsync(".json");

        if (path is null)
            return;

        if (await _settings.ImportAsync(path))
        {
            await ApplyReplacedSettingsAsync();
            return;
        }

        await _dialogs.ShowErrorAsync(
            _localization.GetLocalizedString("/SystemPage/ImportFailedTitle"),
            _localization.GetLocalizedString("/SystemPage/ImportFailedMessage"));
    }

    [RelayCommand]
    private async Task ResetAsync()
    {
        bool confirmed = await _dialogs.ConfirmAsync(
            _localization.GetLocalizedString("/SystemPage/ResetConfirmTitle"),
            _localization.GetLocalizedString("/SystemPage/ResetConfirmMessage"),
            _localization.GetLocalizedString("/SystemPage/ResetConfirmButton"));

        if (!confirmed)
            return;

        _settings.Reset();
        await ApplyReplacedSettingsAsync();
    }

    /// <summary>Updates the page and the app after an import or reset.</summary>
    private async Task ApplyReplacedSettingsAsync()
    {
        LoadSettings();

        var settings = _settings.Current.System;
        _themes.SetTheme(settings.Theme);
        await _localization.SetLanguageAsync(AppLanguage.Resolve(settings.Language));
    }

    [RelayCommand]
    private void OpenDataFolder()
    {
        string folder = Paths.GetDataDirectory();
        Directory.CreateDirectory(folder);

        Process.Start(new ProcessStartInfo
        {
            FileName = folder,
            UseShellExecute = true
        });
    }
}
