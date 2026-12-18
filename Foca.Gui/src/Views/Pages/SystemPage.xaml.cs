using Microsoft.UI;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Controls.Primitives;
using Microsoft.UI.Xaml.Documents;
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Threading.Tasks;
using Windows.ApplicationModel;
using Windows.Globalization;
using Windows.Storage;
using Windows.Storage.Pickers;
using Windows.System;
using WinRT.Interop;

using WinUI3Localizer;
using Foca.Core;
using Foca.Helpers;
using Foca.Services;
using Foca.Settings;

namespace Foca.Views.Pages
{
    /// <summary>
    /// An empty page that can be used on its own or navigated to within a Frame.
    /// </summary>
    public sealed partial class SystemPage : Page
    {
        // Must match the TaskId in Foca.Package/Package.appxmanifest.
        private const string StartupTaskId = "FocaStartup";

        // True while code, not the user, is changing LaunchOnStartupSwitch.
        private bool _updatingStartupSwitch;

        public SystemPage()
        {
            InitializeComponent();

            var s = ServiceLocator.Settings;

            QuitHotkeyPicker.SetHotkey(s.System.Hotkeys.Quit?.ToControlHotkey());
            VisibilityHotkeyPicker.SetHotkey(s.System.Hotkeys.ToggleOverlay?.ToControlHotkey());

            ConfigureHotkeyPicker(QuitHotkeyPicker, other: VisibilityHotkeyPicker);
            ConfigureHotkeyPicker(VisibilityHotkeyPicker, other: QuitHotkeyPicker);

            Loaded += (_, _) => App.MainWindowStatic.Activated += MainWindow_Activated;
            Unloaded += (_, _) => App.MainWindowStatic.Activated -= MainWindow_Activated;

            foreach (ComboBoxItem item in LanguageComboBox.Items)
            {
                if (item.Tag?.ToString() == s.System.Language)
                {
                    LanguageComboBox.SelectedItem = item;
                    break;
                }
            }

            AppSystemThemeButton.IsChecked = s.System.Theme == Foca.Settings.Mode.System;
            AppLightThemeButton.IsChecked = s.System.Theme == Foca.Settings.Mode.Light;
            AppDarkThemeButton.IsChecked = s.System.Theme == Foca.Settings.Mode.Dark;

            LaunchOnStartupSwitch.IsEnabled = false; // until the real state is known
            Loaded += async (_, _) => await InitializeStartupSwitch();

            AutoCheckUpdates.IsEnabled = s.System.AutoCheckForUpdates;
            AutoInstallUpdates.IsEnabled = s.System.AutoUpdate;
        }

        private static void ConfigureHotkeyPicker(Controls.HotkeyPicker picker, Controls.HotkeyPicker other)
        {
            picker.IsUsedElsewhere = hotkey => hotkey == other.Hotkey;

            // Otherwise pressing a hotkey that is in use would trigger the overlay instead of being picked.
            picker.CaptureStarted += async (_, _) => await ServiceLocator.OverlayController.SuspendHotkeysAsync();
            picker.CaptureEnded += async (_, _) => await ServiceLocator.OverlayController.ResumeHotkeysAsync();
        }

        // The hotkeys must work again when the user switches to another window while picking.
        private void MainWindow_Activated(object sender, WindowActivatedEventArgs args)
        {
            if (args.WindowActivationState != WindowActivationState.Deactivated)
                return;

            QuitHotkeyPicker.CancelCapture();
            VisibilityHotkeyPicker.CancelCapture();
        }

        // Windows owns this setting (the user can also change it in Startup Apps),
        // so the switch shows the task's state instead of the one in settings.json.
        private async Task InitializeStartupSwitch()
        {
            // Startup tasks only exist for the installed package.
            if (!RuntimeHelper.IsPackaged)
                return;

            try
            {
                ShowStartupState(await StartupTask.GetAsync(StartupTaskId));
            }
            catch (Exception ex)
            {
                Log.Error("Failed to read the startup task", ex);
            }
        }

        private void ShowStartupState(StartupTask task)
        {
            _updatingStartupSwitch = true;
            LaunchOnStartupSwitch.IsOn = IsStartupEnabled(task);
            _updatingStartupSwitch = false;

            LaunchOnStartupSwitch.IsEnabled = task.State is not
                (StartupTaskState.DisabledByPolicy or StartupTaskState.EnabledByPolicy);
        }

        private static bool IsStartupEnabled(StartupTask task)
            => task.State is StartupTaskState.Enabled or StartupTaskState.EnabledByPolicy;

        private async void LanguageComboBox_SelectionChanged(object sender, SelectionChangedEventArgs e)
        {
            if (LanguageComboBox.SelectedItem is ComboBoxItem item)
            {
                string code = item.Tag?.ToString() ?? "";

                if (string.IsNullOrEmpty(code))
                    code = ApplicationLanguages.Languages[0];

                HashSet<string> supportedLanguages = new()
                {
                    "en-US",
                    "fi-FI",
                };

                if (supportedLanguages.Contains(code))
                {
                    ILocalizer localizer = Localizer.Get();

                    if (localizer is not null)
                        await localizer.SetLanguage(code);
                    else
                        Foca.Core.Log.Error($"LanguageComboBox_SelectionChanged: Failed to get localizer.");
                }

                await ServiceLocator.OverlayController.SaveAndSendSystemPatch(
                    patch =>
                    {
                        patch.Language = code;
                    }
                );
            }

            QuitHotkeyPicker.RefreshText();
            VisibilityHotkeyPicker.RefreshText();
        }

        private async void AppThemeButton_Click(object sender, RoutedEventArgs e)
        {
            var button = (ToggleButton)sender;

            AppSystemThemeButton.IsChecked = button == AppSystemThemeButton;
            AppLightThemeButton.IsChecked = button == AppLightThemeButton;
            AppDarkThemeButton.IsChecked = button == AppDarkThemeButton;

            var window = (Foca.App.Current as Foca.App)?.MainWindow;
            var tb = window?.AppWindow.TitleBar;

            var mode = button == AppSystemThemeButton ? Foca.Settings.Mode.System :
                       button == AppLightThemeButton ? Foca.Settings.Mode.Light :
                       button == AppDarkThemeButton ? Foca.Settings.Mode.Dark :
                       Foca.Settings.Mode.System;

            window?.SetTheme(mode);

            await ServiceLocator.OverlayController.SaveAndSendSystemPatch(
                patch =>
                {
                    patch.Theme = mode;
                }
            );
        }

        private async void VisibilityHotkeyChanged(object sender, Controls.Hotkey? hotkey)
        {
            await ServiceLocator.OverlayController.SaveAndSendSystemPatch(
                patch =>
                {
                    patch.Hotkeys = new HotkeySettingsPatch
                    {
                        ToggleOverlay = Foca.Settings.Hotkey.ChangeTo(hotkey)
                    };
                }
            );
        }

        private async void QuitHotkeyChanged(object sender, Controls.Hotkey? hotkey)
        {
            await ServiceLocator.OverlayController.SaveAndSendSystemPatch(
                patch =>
                {
                    patch.Hotkeys = new HotkeySettingsPatch
                    {
                        Quit = Foca.Settings.Hotkey.ChangeTo(hotkey)
                    };
                }
            );
        }
        private async void StartupAppsHyperlink_Click(Hyperlink sender, HyperlinkClickEventArgs args)
        {
            await Launcher.LaunchUriAsync(new Uri("ms-settings:startupapps"));
        }
        private async void LaunchOnStartupSwitch_Toggled(object sender, RoutedEventArgs e)
        {
            if (_updatingStartupSwitch)
                return;

            bool enable = LaunchOnStartupSwitch.IsOn;
            LaunchOnStartupSwitch.IsEnabled = false;

            try
            {
                var task = await StartupTask.GetAsync(StartupTaskId);

                if (enable)
                    await task.RequestEnableAsync();
                else
                    task.Disable();

                // Windows refuses to enable a task the user turned off in Startup Apps,
                // so read the result back instead of assuming it worked.
                task = await StartupTask.GetAsync(StartupTaskId);
                ShowStartupState(task);

                bool enabled = IsStartupEnabled(task);

                if (enabled != enable)
                    Log.Warning($"Launch on startup not changed, state: {task.State}");

                await ServiceLocator.OverlayController.SaveAndSendSystemPatch(
                    patch => patch.LaunchOnStartup = enabled);
            }
            catch (Exception ex)
            {
                Log.Error("Failed to change launch on startup", ex);
                await InitializeStartupSwitch();
            }
        }


        private async void ExportButtonClicked(object sender, RoutedEventArgs e)
        {
            var picker = new FileSavePicker();

            InitializeWithWindow.Initialize(
                picker,
                WindowNative.GetWindowHandle(App.MainWindowStatic)
            );

            picker.SuggestedFileName = "settings.json";
            picker.FileTypeChoices.Add(
                "JSON Settings",
                new[] { ".json" }
            );

            StorageFile? destination = await picker
                .PickSaveFileAsync()
                .AsTask();

            if (destination == null)
                return;

            try
            {
                // The file can be slightly behind the settings in memory.
                await SettingsSaver.SaveNowAsync();

                string json = await File.ReadAllTextAsync(Paths.GetSettingsFile());
                await File.WriteAllTextAsync(destination.Path, json);
            }
            catch (Exception ex)
            {
                Log.Error("Failed to export settings", ex);
            }
        }

        private async void ImportButtonClicked(object sender, RoutedEventArgs e)
        {
            var picker = new FileOpenPicker();

            InitializeWithWindow.Initialize(
                picker,
                WindowNative.GetWindowHandle(App.MainWindowStatic)
            );

            picker.FileTypeFilter.Add(".json");

            StorageFile? source = await picker
                .PickSingleFileAsync()
                .AsTask();

            if (source == null)
                return;

            var previousSettings = ServiceLocator.Settings;
            Settings.AppSettings? importedSettings = null;

            try
            {
                string json = await File.ReadAllTextAsync(source.Path);
                importedSettings = SettingsManager.TryParseImport(json);

                if (importedSettings is not null)
                {
                    // Replace the in-memory settings first, so no other save can write the old ones.
                    ServiceLocator.Settings = importedSettings;
                    await SettingsSaver.SaveNowAsync();
                }
            }
            catch (Exception ex)
            {
                Log.Error("Failed to import settings", ex);
                ServiceLocator.Settings = previousSettings;
                importedSettings = null;
            }

            if (importedSettings is null)
            {
                await ShowImportFailedAsync();
                return;
            }

            await ApplyReplacedSettingsAsync();
        }

        /// <summary>Updates the app and the overlay after an import or reset.</summary>
        private async Task ApplyReplacedSettingsAsync()
        {
            App.MainWindowStatic.SetTheme(ServiceLocator.Settings.System.Theme);

            // A new page shows the new values, and applies the language when it selects it.
            Frame.Navigate(typeof(SystemPage));

            await ServiceLocator.OverlayController.ReapplySettingsAsync();
        }

        private async Task ShowImportFailedAsync()
        {
            var l = Localizer.Get();

            var dialog = new ContentDialog
            {
                XamlRoot = App.MainWindowStatic.Content.XamlRoot,
                RequestedTheme = ActualTheme,
                Title = l.GetLocalizedString("/SystemPage/ImportFailedTitle"),
                Content = l.GetLocalizedString("/SystemPage/ImportFailedMessage"),
                CloseButtonText = l.GetLocalizedString("/SystemPage/ImportFailedClose")
            };

            await dialog.ShowAsync();
        }

        private async void ResetSettingsButtonClicked(object sender, RoutedEventArgs e)
        {
            ServiceLocator.Settings = new Settings.AppSettings();
            SettingsSaver.Schedule();

            await ApplyReplacedSettingsAsync();
        }

        private void OpenDataFolderButtonClicked(object sender, RoutedEventArgs e)
        {
            string folder = Path.Combine(
                Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
                "Foca"
            );

            Directory.CreateDirectory(folder);

            Process.Start(new ProcessStartInfo
            {
                FileName = folder,
                UseShellExecute = true
            });
        }


        private async void AutoCheckUpdates_Toggled(object sender, RoutedEventArgs e)
        {

        }

        private async void AutoInstallUpdates_Toggled(object sender, RoutedEventArgs e)
        {

        }



    }
}
