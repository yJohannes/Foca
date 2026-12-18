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
using Foca.Services;
using Foca.Settings;

namespace Foca.Views.Pages
{
    /// <summary>
    /// An empty page that can be used on its own or navigated to within a Frame.
    /// </summary>
    public sealed partial class SystemPage : Page
    {
        private StartupTask? _startupTask;


        public SystemPage()
        {
            InitializeComponent();

            var s = ServiceLocator.Settings;

            QuitHotkeyPicker.SetHotkey(s.System.Hotkeys.Quit?.ToControlHotkey());
            VisibilityHotkeyPicker.SetHotkey(s.System.Hotkeys.ToggleOverlay?.ToControlHotkey());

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

            //Loaded += async (_, _) => await InitializeStartupSwitch();

            AutoCheckUpdates.IsEnabled = s.System.AutoCheckForUpdates;
            AutoInstallUpdates.IsEnabled = s.System.AutoUpdate;
        }

        //private async Task InitializeStartupSwitch()
        //{
        //    _startupTask = await StartupTask.GetAsync("FocaStartup");

        //    LaunchOnStartupSwitch.IsOn =
        //        _startupTask.State == StartupTaskState.Enabled;
        //}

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
            //    _startupTask ??= await StartupTask.GetAsync("FocaStartup");

            //    if (LaunchOnStartupSwitch.IsOn)
            //        await _startupTask.RequestEnableAsync();
            //    else
            //        _startupTask.Disable();
        }


        private async void ExportButtonClicked(object sender, RoutedEventArgs e)
        {
            string settingsPath = Paths.GetSettingsFile();

            if (!File.Exists(settingsPath))
                return;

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

            string json = await File.ReadAllTextAsync(settingsPath);

            await File.WriteAllTextAsync(destination.Path, json);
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

            Settings.AppSettings? importedSettings = null;

            try
            {
                string json = await File.ReadAllTextAsync(source.Path);
                importedSettings = SettingsManager.TryParseImport(json);

                if (importedSettings is not null)
                    await SettingsManager.SaveAsync(importedSettings, Paths.GetSettingsFile());
            }
            catch (Exception ex)
            {
                Log.Error("Failed to import settings", ex);
                importedSettings = null;
            }

            if (importedSettings is null)
            {
                await ShowImportFailedAsync();
                return;
            }

            // Replace the in-memory settings
            ServiceLocator.Settings = importedSettings;

            Frame.Navigate(typeof(SystemPage));

            await ServiceLocator.OverlayController.ReapplyOverlaySettingsAsync();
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
            string settingsPath = Paths.GetSettingsFile();

            if (File.Exists(settingsPath))
            {
                File.Delete(settingsPath);
            }

            ServiceLocator.Settings = new Settings.AppSettings();

            Frame.Navigate(typeof(SystemPage));


            await ServiceLocator.OverlayController.ReapplyOverlaySettingsAsync();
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
