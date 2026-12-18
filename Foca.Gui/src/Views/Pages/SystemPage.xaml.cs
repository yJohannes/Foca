using System;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Threading.Tasks;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Controls.Primitives;
using Microsoft.UI.Xaml.Documents;
using Windows.System;
using WinUI3Localizer;

using Foca.Core;
using Foca.Ipc;
using Foca.Services;
using Foca.Settings;

namespace Foca.Views.Pages;

/// <summary>Hotkeys, language, app theme, startup, updates, and backing up the settings.</summary>
public sealed partial class SystemPage : Page
{
    private readonly OverlayController _overlay = ServiceLocator.OverlayController;
    private readonly StartupService _startup = new();
    private readonly SettingsTransferService _transfer = new();
    private readonly DialogService _dialogs = new(App.MainWindowStatic);

    // True while code, not the user, is changing LaunchOnStartupSwitch.
    private bool _updatingStartupSwitch;

    public SystemPage()
    {
        InitializeComponent();

        var system = ServiceLocator.Settings.System;

        QuitHotkeyPicker.SetHotkey(system.Hotkeys.Quit?.ToControlHotkey());
        VisibilityHotkeyPicker.SetHotkey(system.Hotkeys.ToggleOverlay?.ToControlHotkey());
        ConfigureHotkeyPicker(QuitHotkeyPicker, other: VisibilityHotkeyPicker);
        ConfigureHotkeyPicker(VisibilityHotkeyPicker, other: QuitHotkeyPicker);

        LanguageComboBox.SelectedItem = LanguageComboBox.Items
            .OfType<ComboBoxItem>()
            .FirstOrDefault(item => item.Tag?.ToString() == system.Language);

        ShowTheme(system.Theme);

        LaunchOnStartupSwitch.IsEnabled = false; // until the real state is known

        AutoCheckUpdates.IsEnabled = system.AutoCheckForUpdates;
        AutoInstallUpdates.IsEnabled = system.AutoUpdate;

        Loaded += SystemPage_Loaded;
        Unloaded += SystemPage_Unloaded;
    }

    private async void SystemPage_Loaded(object sender, RoutedEventArgs e)
    {
        App.MainWindowStatic.Activated += MainWindow_Activated;

        ShowStartupState(await _startup.GetStateAsync());
    }

    private void SystemPage_Unloaded(object sender, RoutedEventArgs e)
        => App.MainWindowStatic.Activated -= MainWindow_Activated;

    // ------------------------------------------------------------------
    // Hotkeys
    // ------------------------------------------------------------------

    private void ConfigureHotkeyPicker(Controls.HotkeyPicker picker, Controls.HotkeyPicker other)
    {
        picker.IsUsedElsewhere = hotkey => hotkey == other.Hotkey;

        // Otherwise pressing a hotkey that is in use would trigger the overlay instead of being picked.
        picker.CaptureStarted += async (_, _) => await _overlay.SuspendHotkeysAsync();
        picker.CaptureEnded += async (_, _) => await _overlay.ResumeHotkeysAsync();
    }

    // The hotkeys must work again when the user switches to another window while picking.
    private void MainWindow_Activated(object sender, WindowActivatedEventArgs args)
    {
        if (args.WindowActivationState != WindowActivationState.Deactivated)
            return;

        QuitHotkeyPicker.CancelCapture();
        VisibilityHotkeyPicker.CancelCapture();
    }

    private async void VisibilityHotkeyChanged(object sender, Controls.Hotkey? hotkey)
        => await SaveHotkeysAsync(new HotkeySettingsPatch { ToggleOverlay = Foca.Settings.Hotkey.ChangeTo(hotkey) });

    private async void QuitHotkeyChanged(object sender, Controls.Hotkey? hotkey)
        => await SaveHotkeysAsync(new HotkeySettingsPatch { Quit = Foca.Settings.Hotkey.ChangeTo(hotkey) });

    private Task SaveHotkeysAsync(HotkeySettingsPatch hotkeys)
        => _overlay.SaveAndSendSystemPatch(patch => patch.Hotkeys = hotkeys);

    // ------------------------------------------------------------------
    // Language and theme
    // ------------------------------------------------------------------

    private async void LanguageComboBox_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
        if (LanguageComboBox.SelectedItem is ComboBoxItem item)
        {
            // Save the choice itself ("system"), not the language it currently means.
            string language = item.Tag?.ToString() ?? AppLanguage.System;

            await Localizer.Get().SetLanguage(AppLanguage.Resolve(language));
            await _overlay.SaveAndSendSystemPatch(patch => patch.Language = language);
        }

        QuitHotkeyPicker.RefreshText();
        VisibilityHotkeyPicker.RefreshText();
    }

    private async void AppThemeButton_Click(object sender, RoutedEventArgs e)
    {
        var button = (ToggleButton)sender;

        var theme = button == AppLightThemeButton ? Mode.Light
                  : button == AppDarkThemeButton ? Mode.Dark
                  : Mode.System;

        ShowTheme(theme);
        App.MainWindowStatic.SetTheme(theme);

        await _overlay.SaveAndSendSystemPatch(patch => patch.Theme = theme);
    }

    private void ShowTheme(Mode theme)
    {
        AppSystemThemeButton.IsChecked = theme == Mode.System;
        AppLightThemeButton.IsChecked = theme == Mode.Light;
        AppDarkThemeButton.IsChecked = theme == Mode.Dark;
    }

    // ------------------------------------------------------------------
    // Launch on startup
    // ------------------------------------------------------------------

    private async void LaunchOnStartupSwitch_Toggled(object sender, RoutedEventArgs e)
    {
        if (_updatingStartupSwitch)
            return;

        LaunchOnStartupSwitch.IsEnabled = false;

        var state = await _startup.SetEnabledAsync(LaunchOnStartupSwitch.IsOn);
        ShowStartupState(state);

        await _overlay.SaveAndSendSystemPatch(patch => patch.LaunchOnStartup = state.IsEnabled);
    }

    private void ShowStartupState(StartupState state)
    {
        _updatingStartupSwitch = true;
        LaunchOnStartupSwitch.IsOn = state.IsEnabled;
        _updatingStartupSwitch = false;

        LaunchOnStartupSwitch.IsEnabled = state.CanChange;
    }

    private async void StartupAppsHyperlink_Click(Hyperlink sender, HyperlinkClickEventArgs args)
        => await Launcher.LaunchUriAsync(new Uri("ms-settings:startupapps"));

    // ------------------------------------------------------------------
    // Updates (not implemented yet)
    // ------------------------------------------------------------------

    private void AutoCheckUpdates_Toggled(object sender, RoutedEventArgs e)
    {
    }

    private void AutoInstallUpdates_Toggled(object sender, RoutedEventArgs e)
    {
    }

    // ------------------------------------------------------------------
    // Backup, restore and reset
    // ------------------------------------------------------------------

    private async void ExportButtonClicked(object sender, RoutedEventArgs e)
    {
        string? path = await _dialogs.PickSaveFileAsync("settings.json", "JSON Settings", ".json");

        if (path is null || await _transfer.ExportAsync(path))
            return;

        var l = Localizer.Get();
        await _dialogs.ShowErrorAsync(
            l.GetLocalizedString("/SystemPage/ExportFailedTitle"),
            l.GetLocalizedString("/SystemPage/ExportFailedMessage"));
    }

    private async void ImportButtonClicked(object sender, RoutedEventArgs e)
    {
        string? path = await _dialogs.PickOpenFileAsync(".json");

        if (path is null)
            return;

        if (await _transfer.ImportAsync(path))
        {
            await ApplyReplacedSettingsAsync();
            return;
        }

        var l = Localizer.Get();
        await _dialogs.ShowErrorAsync(
            l.GetLocalizedString("/SystemPage/ImportFailedTitle"),
            l.GetLocalizedString("/SystemPage/ImportFailedMessage"));
    }

    private async void ResetSettingsButtonClicked(object sender, RoutedEventArgs e)
    {
        _transfer.Reset();
        await ApplyReplacedSettingsAsync();
    }

    /// <summary>Updates the app and the overlay after an import or reset.</summary>
    private async Task ApplyReplacedSettingsAsync()
    {
        App.MainWindowStatic.SetTheme(ServiceLocator.Settings.System.Theme);

        // A new page shows the new values, and applies the language when it selects it.
        Frame.Navigate(typeof(SystemPage));

        await _overlay.ReapplySettingsAsync();
    }

    private void OpenDataFolderButtonClicked(object sender, RoutedEventArgs e)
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
