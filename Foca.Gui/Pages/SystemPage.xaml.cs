using Foca.Controls;
using Microsoft.UI.Windowing;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Controls.Primitives;

// To learn more about WinUI, the WinUI project structure,
// and more about our project templates, see: http://aka.ms/winui-project-info.

namespace Foca.Pages
{
    /// <summary>
    /// An empty page that can be used on its own or navigated to within a Frame.
    /// </summary>
    public sealed partial class SystemPage : Page
    {
        public SystemPage()
        {
            InitializeComponent();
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
    }
}
