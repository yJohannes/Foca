using Foca.Controls;
using Foca.Helpers;
using Foca.Pages;
using Foca.Services;
using Microsoft.UI;
using Microsoft.UI.Windowing;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Media;
using Microsoft.UI.Xaml.Navigation;
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Threading;
using System.Threading.Tasks;
using Windows.Graphics;
using WinRT.Interop;


// To learn more about WinUI, the WinUI project structure,
// and more about our project templates, see: http://aka.ms/winui-project-info.

namespace Foca
{
    /// <summary>
    /// An empty window that can be used on its own or navigated to within a Frame.
    /// </summary>
    public sealed partial class MainWindow : Window
    {
        public AppWindow AppWindow { get; } = null!; 

        private readonly HomePage _homePage = new();
        private readonly LayersPage _layersPage = new();
        private readonly OverlayPage _overlayPage = new();
        private readonly SystemPage _systemPage = new();
        private readonly AboutPage _aboutPage = new();

        private readonly Dictionary<Type, NavigationViewItem> _navItems;

        public MainWindow()
        {
            this.InitializeComponent();

            AppWindow = GetAppWindow();
            _navItems = new()
            {
                { typeof(HomePage), HomeItem },
                { typeof(OverlayPage), OverlayItem },
                { typeof(LayersPage), LayersItem },
                { typeof(SystemPage), SystemItem },
                { typeof(AboutPage), AboutItem },
            };

            PageHost.Navigate(typeof(HomePage));

            GlobalHotkeyService.WindowHandle = WindowNative.GetWindowHandle(this);

            ConfigureWindow();
            ConfigureEvents();

            // Cheap hack to update the FocaRunToggleButton state every second,
            // since we don't have a way to know when the overlay is
            // started/stopped from outside the app.
            StartPipePingLoop();

            //PageHost.Content = _homePage;
        }

        private AppWindow GetAppWindow()
        {
            var hwnd = WindowNative.GetWindowHandle(this);
            var windowId = Win32Interop.GetWindowIdFromWindow(hwnd);
            return AppWindow.GetFromWindowId(windowId);
        }

        private void ConfigureWindow()
        {
            ExtendsContentIntoTitleBar = true;
            SetTitleBar(AppTitleBar);

            AppWindow.TitleBar.PreferredHeightOption = TitleBarHeightOption.Tall;
            AppWindow.SetIcon("Assets/templogo256.ico");

            const int width = 1040;
            const int height = 1280;

            AppWindow.Resize(new SizeInt32(
                width,
                height
            ));

            AppWindow.Move(new PointInt32(
                Win32.GetSystemMetrics(Win32.SM_CXSCREEN) / 2 - width / 2,
                Win32.GetSystemMetrics(Win32.SM_CYSCREEN) / 2 - height / 2
            ));
        }

        private void ConfigureEvents()
        {
            Root.ActualThemeChanged += (s, e) =>
            {
                if (Root.ActualTheme == ElementTheme.Dark)
                {
                    AppWindow.TitleBar.ButtonForegroundColor = Colors.White;
                    AppWindow.TitleBar.ButtonHoverForegroundColor = Colors.White;
                }
                else
                {
                    AppWindow.TitleBar.ButtonForegroundColor = Colors.Black;
                    AppWindow.TitleBar.ButtonHoverForegroundColor = Colors.Black;
                }
            };
        }

        private void MainNavigationView_SelectionChanged(
            NavigationView sender,
            NavigationViewSelectionChangedEventArgs args)
        {
            if (args.SelectedItemContainer?.Tag is string pageTypeName)
                NavigateTo(pageTypeName);
        }

        private void MainNavigationView_BackRequested(
            NavigationView sender,
            NavigationViewBackRequestedEventArgs args)
        {
            if (PageHost.CanGoBack)
                PageHost.GoBack();
        }

        private void PageHost_Navigated(object sender, NavigationEventArgs e)
        {
            if (_navItems.TryGetValue(e.SourcePageType, out var item))
                MainNavigationView.SelectedItem = item;

            MainNavigationView.IsBackEnabled = PageHost.CanGoBack;
        }

        private async void FocaRunToggleButton_Tapped(object sender, RoutedEventArgs e)
        {
            bool running = await ServiceLocator.OverlayController.TryConnectAsync();

            SetFocaRunToggleButtonState(!running);

            if (running)
            {
                var result = await ServiceLocator.OverlayController.TryStopOverlay();
                Debug.WriteLine($"TryStopOverlay result: {result}");
            }
            else
            {
                var result = await ServiceLocator.OverlayController.TryLaunchOverlay();
                Debug.WriteLine($"TryLaunchOverlay result: {result}");
            }
        }
        
        public void NavigateTo(Type pageType)
        {
            PageHost.Navigate(pageType);
        }

        public void NavigateTo(string pageTypeName)
        {
            var pageType = Type.GetType(pageTypeName);
            if (pageType != null)
                PageHost.Navigate(pageType);
        }
        
        public void SetTheme(ElementTheme theme)
        {
            Root.RequestedTheme = theme;
        }

        private void SetFocaRunToggleButtonState(bool isRunning)
        {
            if (isRunning)
            {
                FocaRunToggleButtonText.Text = "Running";
                FocaRunToggleButtonIcon.Glyph = "\uE71A"; // Stop
                FocaRunToggleButtonIcon.Foreground = new SolidColorBrush(Colors.IndianRed);
            }
            else
            {
                FocaRunToggleButtonText.Text = "Start";
                FocaRunToggleButtonIcon.Glyph = "\uE768"; // Play
                FocaRunToggleButtonIcon.Foreground = new SolidColorBrush(Colors.LimeGreen);
            }
        }
        public async void StartPipePingLoop(CancellationToken cancellationToken = default)
        {
            while (true)
            {
                if (cancellationToken.IsCancellationRequested)
                    break;


                bool running = await ServiceLocator.OverlayController.TryPingAsync(cancellationToken);
                Debug.WriteLine("Ping result, running: " + running);

                SetFocaRunToggleButtonState(running);

                await Task.Delay(1000, cancellationToken);
            }
        }

    }
}