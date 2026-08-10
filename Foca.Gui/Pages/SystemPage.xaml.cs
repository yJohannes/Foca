using Foca.Controls;
using Foca.Core;
using Foca.Services;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Controls.Primitives;
using Microsoft.UI.Xaml.Documents;
using System;
using System.IO;
using System.Threading.Tasks;
using Windows.ApplicationModel;
using Windows.Storage;
using Windows.Storage.Pickers;
using Windows.System;
using WinRT.Interop;


namespace Foca.Pages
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
            
            AppSystemThemeButton.IsChecked = s.System.Theme == Foca.Settings.Mode.System;
            AppLightThemeButton.IsChecked = s.System.Theme == Foca.Settings.Mode.Light;
            AppDarkThemeButton.IsChecked = s.System.Theme == Foca.Settings.Mode.Dark;

            Loaded += async (_, _) => await InitializeStartupSwitch();
        }

        private async Task InitializeStartupSwitch()
        {
            _startupTask = await StartupTask.GetAsync("FocaStartup");

            LaunchOnStartupSwitch.IsOn =
                _startupTask.State == StartupTaskState.Enabled;
        }

        private void LanguageComboBox_SelectionChanged(object sender, SelectionChangedEventArgs e)
        {

        }

        private void AppThemeButton_Click(object sender, RoutedEventArgs e)
        {
            var button = (ToggleButton)sender;

            AppSystemThemeButton.IsChecked = button == AppSystemThemeButton;
            AppLightThemeButton.IsChecked = button == AppLightThemeButton;
            AppDarkThemeButton.IsChecked = button == AppDarkThemeButton;

            var window = (Foca.App.Current as Foca.App)?.MainWindow;
            var tb = window?.AppWindow.TitleBar;

            if (button == AppSystemThemeButton)
            {
                window?.SetTheme(ElementTheme.Default);
            }
            else if (button == AppLightThemeButton)
            {
                window?.SetTheme(ElementTheme.Light);
            }
            else if (button == AppDarkThemeButton)
            {
                window?.SetTheme(ElementTheme.Dark);
            }
        }

        private void VisibilityHotkeyChanged(object sender, Hotkey hotkey)
        {
            var picker = (HotkeyPicker)sender;

        }

        private void QuitHotkeyChanged(object sender, Hotkey hotkey)
        {
            var picker = (HotkeyPicker)sender;
        }
        private async void StartupAppsHyperlink_Click(Hyperlink sender, HyperlinkClickEventArgs args)
        {
            await Launcher.LaunchUriAsync(new Uri("ms-settings:startupapps"));
        }
        private async void LaunchOnStartupSwitch_Toggled(object sender, RoutedEventArgs e)
        {
            _startupTask ??= await StartupTask.GetAsync("FocaStartup");

            if (LaunchOnStartupSwitch.IsOn)
                await _startupTask.RequestEnableAsync();
            else
                _startupTask.Disable();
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

            string json = await File.ReadAllTextAsync(source.Path);

            // Replace your application's settings file
            await File.WriteAllTextAsync(
                Paths.GetSettingsFile(),
                json
            );

            // If your app has settings loaded in memory,
            // reload them here.

            Frame.Navigate(typeof(SystemPage));
        }
    }
}
