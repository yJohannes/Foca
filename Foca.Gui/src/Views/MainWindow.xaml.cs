using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Threading;
using System.Threading.Tasks;
using System.Text.Json;

using Microsoft.UI;
using Microsoft.UI.Dispatching;
using Microsoft.UI.Windowing;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Media;
using Microsoft.UI.Xaml.Navigation;
using Windows.Graphics;
using WinRT.Interop;

using WinUI3Localizer;

using Foca.Core;
using Foca.Services;
using Foca.Settings;
using Foca.Views.Pages;
using Foca.Views.Controls;
using Foca.Interop;


namespace Foca
{
    public sealed partial class MainWindow : Window
    {
        private readonly Dictionary<Type, NavigationViewItem> _navItems;

        private CancellationTokenSource? _saveCts;
        private Task _saveTask = Task.CompletedTask;

        // Set as soon as shutdown starts. Stops all background work from touching UI/IPC.
        private bool _isAppWindowClosing;

        // Set once shutdown work is done and the window may really close.
        private bool _isShutdownComplete;

        private readonly CancellationTokenSource _pingCts = new();
        private Task _pingTask = Task.CompletedTask;

        public MainWindow()
        {
            this.InitializeComponent();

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

            ConfigureEvents();
            ConfigureAppWindow();

            ServiceLocator.InitOverlayIpc();

            var overlay = ServiceLocator.OverlayController;
            overlay.ConnectionChanged += OnOverlayConnectionChanged;
            SetFocaRunToggleButtonState(overlay.IsConnected);

            // Cheap hack to update the FocaRunToggleButton state every second,
            // since we don't have a way to know when the overlay is
            // started/stopped from outside the app.
            _pingTask = StartPipePingLoop(_pingCts.Token);

        }

        private void ConfigureAppWindow()
        {
            ExtendsContentIntoTitleBar = true;
            SetTitleBar(AppTitleBar);

            AppWindow.TitleBar.PreferredHeightOption = TitleBarHeightOption.Tall;
            AppWindow.SetIcon("Assets/foca-logo-black-white.ico");

            var s = ServiceLocator.Settings;

            int width = s.Window.Width;
            int height = s.Window.Height;

            var savedRect = new RectInt32(s.Window.X, s.Window.Y, width, height);

            // Center if there is no saved position, or if it is on a monitor that is gone.
            if (s.Window.X == -1 || s.Window.Y == -1 ||
                DisplayArea.GetFromRect(savedRect, DisplayAreaFallback.None) is null)
            {
                AppWindow.Move(new PointInt32(
                    (Win32.GetSystemMetrics(Win32.SM_CXSCREEN) - width) / 2,
                    (Win32.GetSystemMetrics(Win32.SM_CYSCREEN) - height) / 2
                ));
            }
            else
            {
                AppWindow.Move(new PointInt32(
                    s.Window.X,
                    s.Window.Y
                ));
            }

            // Resize after moving: crossing to a monitor with another DPI rescales the window.
            AppWindow.Resize(new SizeInt32(
                width,
                height
            ));

            SetTheme(ServiceLocator.Settings.System.Theme);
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

            AppWindow.Changed += AppWindow_Changed;
            AppWindow.Closing += AppWindow_Closing;
            this.Closed += MainWindow_Closed;
        }

        private async void AppWindow_Closing(
            AppWindow sender,
            AppWindowClosingEventArgs args)
        {
            // Second pass: shutdown work is finished, let the window close.
            if (_isShutdownComplete)
                return;

            // Hold the window open until the async shutdown work is done,
            // otherwise the process can exit mid-save.
            args.Cancel = true;

            // Ignore repeated close requests while shutdown is already running.
            if (_isAppWindowClosing)
                return;

            _isAppWindowClosing = true;

            // Always leave the Closing event before doing anything else. If every
            // await below completes synchronously, the code would otherwise run
            // (and call Close()) re-entrantly inside the event, which makes WinUI
            // fail fast with 0xC000027B.
            await Task.Yield();

            try
            {
                _pingCts.Cancel();

                ServiceLocator.OverlayController.ConnectionChanged -= OnOverlayConnectionChanged;
                AppWindow.Changed -= AppWindow_Changed;

                // A move or resize just before closing hasn't been recorded yet.
                if (!_saveTask.IsCompleted && CreateWindowPatch() is { } windowPatch)
                    SettingsSync.Apply(ServiceLocator.Settings, windowPatch);

                // The final save below covers everything still pending.
                _saveCts?.Cancel();

                // Let in-flight background work finish (bounded, in case an
                // IPC call ignores cancellation) so it can't race the final save.
                using (var timeoutCts = new CancellationTokenSource())
                {
                    var timeoutTask = Task.Delay(2000, timeoutCts.Token);

                    await Task.WhenAny(
                        Task.WhenAll(_pingTask, _saveTask),
                        timeoutTask);

                    timeoutCts.Cancel();
                }

                await SettingsSaver.SaveNowAsync();
            }
            catch (Exception ex)
            {
                Log.Error($"Error during shutdown: {ex}");
            }
            finally
            {
                _isShutdownComplete = true;
                CloseWindowDeferred();
            }
        }

        // Closes the window from a fresh dispatcher callback, never from inside
        // a window event handler.
        private void CloseWindowDeferred()
        {
            bool queued = DispatcherQueue.TryEnqueue(DispatcherQueuePriority.Low, () =>
            {
                try
                {
                    Close();
                }
                catch (Exception ex)
                {
                    Log.Error($"Failed to close window: {ex}");
                    Application.Current.Exit();
                }
            });

            // Dispatcher is already shut down: nothing left to do but exit.
            if (!queued)
                Application.Current.Exit();
        }

        private void MainWindow_Closed(object sender, WindowEventArgs args)
        {
            // Only dispose when nothing can still be using the sources.
            if (_pingTask.IsCompleted)
                _pingCts.Dispose();

            _saveCts?.Dispose();
            _saveCts = null;
        }

        private void AppWindow_Changed(
            AppWindow sender,
            AppWindowChangedEventArgs args)
        {
            if (_isAppWindowClosing)
                return;

            if (!(args.DidPositionChange || args.DidSizeChange))
                return;

            _saveCts?.Cancel();
            _saveCts?.Dispose();

            _saveCts = new CancellationTokenSource();

            _saveTask = SaveWindowSettingsAsync(_saveCts.Token);
        }

        private async Task SaveWindowSettingsAsync(CancellationToken token)
        {
            try
            {
                await Task.Delay(1000, token);

                if (_isAppWindowClosing || token.IsCancellationRequested)
                    return;

                if (CreateWindowPatch() is { } patch)
                    await ServiceLocator.OverlayController.SaveAndSendPatch(patch);
            }
            catch (OperationCanceledException)
            {
                // Another move/resize occurred.
            }
            catch (Exception ex)
            {
                Log.Error($"Failed to save window settings: {ex}");
            }
        }

        /// <summary>The current window bounds, or null if they shouldn't be remembered.</summary>
        private SettingsPatch? CreateWindowPatch()
        {
            // Minimized windows report a position of -32000, and a maximized size
            // shouldn't replace the normal one.
            if (AppWindow.Presenter is OverlappedPresenter presenter &&
                presenter.State != OverlappedPresenterState.Restored)
                return null;

            // Outer size, because that is what AppWindow.Resize expects.
            var position = AppWindow.Position;
            var size = AppWindow.Size;

            if (size.Width < 100 || size.Height < 100)
                return null;

            return new SettingsPatch
            {
                Window = new WindowSettingsPatch
                {
                    X = position.X,
                    Y = position.Y,
                    Width = size.Width,
                    Height = size.Height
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

        private void OnOverlayConnectionChanged(bool connected)
            => DispatcherQueue.TryEnqueue(() => SetFocaRunToggleButtonState(connected));

        private async void FocaRunToggleButton_Tapped(object sender, RoutedEventArgs e)
        {
            try
            {
                var overlay = ServiceLocator.OverlayController;

                bool result = overlay.IsConnected
                    ? await overlay.TryStopOverlay()
                    : await overlay.TryLaunchOverlay();

                Debug.WriteLine($"Toggle result: {result}");
                // No manual state update: the ConnectionChanged event does it.
            }
            catch (Exception ex)
            {
                Log.Error($"Failed to toggle overlay: {ex}");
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

        public void SetTheme(Mode theme)
        {
            Root.RequestedTheme = theme switch
            {
                Mode.System => ElementTheme.Default,
                Mode.Light => ElementTheme.Light,
                Mode.Dark => ElementTheme.Dark,
                _ => ElementTheme.Default
            };
        }

        private void SetFocaRunToggleButtonState(bool isRunning)
        {
            if (_isAppWindowClosing)
                return;

            var l = Localizer.Get();

            if (isRunning)
            {
                FocaRunToggleButtonText.Text =
                    l.GetLocalizedString("/MainWindow/FocaRunToggleButtonTextStop");
                FocaRunToggleButtonIcon.Glyph = "\uE71A"; // Stop
                FocaRunToggleButtonIcon.Foreground = new SolidColorBrush(Colors.IndianRed);
            }
            else
            {
                FocaRunToggleButtonText.Text =
                    l.GetLocalizedString("/MainWindow/FocaRunToggleButtonTextStart");
                FocaRunToggleButtonIcon.Glyph = "\uE768"; // Play
                FocaRunToggleButtonIcon.Foreground = new SolidColorBrush(Colors.LimeGreen);
            }
        }

        public async Task StartPipePingLoop(CancellationToken cancellationToken = default)
        {
            try
            {
                while (!cancellationToken.IsCancellationRequested)
                {
                    bool running = await ServiceLocator.OverlayController
                        .TryPingAsync(cancellationToken);

                    if (cancellationToken.IsCancellationRequested)
                        break;

                    Log.Trace("Pinging overlay: pong = " + running);

                    SetFocaRunToggleButtonState(running);

                    await Task.Delay(1000, cancellationToken);
                }
            }
            catch (OperationCanceledException)
            {
                // Expected during shutdown.
            }
            catch (Exception ex)
            {
                Log.Error($"Ping loop failed: {ex}");
            }
        }

    }
}