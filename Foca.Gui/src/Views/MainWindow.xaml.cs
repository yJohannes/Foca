using System;
using System.Collections.Generic;
using System.Threading.Tasks;

using Microsoft.UI;
using Microsoft.UI.Dispatching;
using Microsoft.UI.Windowing;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Media;
using Microsoft.UI.Xaml.Navigation;

using WinUI3Localizer;

using Foca.Core;
using Foca.Services;
using Foca.Settings;
using Foca.Views.Pages;

namespace Foca.Views;

public sealed partial class MainWindow : Window, IThemeService
{
    // Room for all the tabs in every language. Grows with the scale of the screen.
    private const int MinimumWidth = 520;
    private const int MinimumHeight = 400;

    private readonly Dictionary<Type, NavigationViewItem> _navItems;

    private readonly WindowPlacement _placement;

    // Set as soon as shutdown starts. Stops all background work from touching UI/IPC.
    private bool _isAppWindowClosing;

    // Set once shutdown work is done and the window may really close.
    private bool _isShutdownComplete;

    public MainWindow()
    {
        InitializeComponent();

        _placement = new WindowPlacement(AppWindow, ServiceLocator.Settings);

        _navItems = new()
        {
            { typeof(HomePage), HomeItem },
            { typeof(OverlayPage), OverlayItem },
            { typeof(LayersPage), LayersItem },
            { typeof(SystemPage), SystemItem },
            { typeof(AboutPage), AboutItem },
        };

        PageHost.Navigate(typeof(HomePage));

        ConfigureEvents();
        ConfigureAppWindow();

        ServiceLocator.InitOverlayIpc();

        var overlay = ServiceLocator.OverlayController;
        overlay.DimmingChanged += UpdateRunToggleButton;
        overlay.QuitRequested += () => DispatcherQueue.TryEnqueue(SaveAndClose);
        SetFocaRunToggleButtonState(overlay.IsDimming);

        if (ServiceLocator.Settings.Current.System.StartDimmingOnOpen)
            StartDimmingOnOpen();

        // The button text is set from code, so the localizer doesn't update it.
        Localizer.Get().LanguageChanged += (_, _) => UpdateRunToggleButton();
    }

    private void ConfigureAppWindow()
    {
        ExtendsContentIntoTitleBar = true;
        SetTitleBar(AppTitleBar);

        AppWindow.TitleBar.PreferredHeightOption = TitleBarHeightOption.Tall;
        AppWindow.SetIcon("Assets/foca-logo-black-white.ico");

        _placement.Restore();
        SetTheme(ServiceLocator.Settings.Current.System.Theme);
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

        AppWindow.Closing += AppWindow_Closing;

        Root.Loaded += (_, _) =>
        {
            SetMinimumSize();
            Root.XamlRoot.Changed += (_, _) => SetMinimumSize(); // the scale may have changed
        };
    }

    private void SetMinimumSize()
    {
        if (AppWindow.Presenter is not OverlappedPresenter presenter)
            return;

        double scale = Root.XamlRoot.RasterizationScale;
        int width = (int)Math.Ceiling(MinimumWidth * scale);
        int height = (int)Math.Ceiling(MinimumHeight * scale);

        if (presenter.PreferredMinimumWidth == width && presenter.PreferredMinimumHeight == height)
            return;

        presenter.PreferredMinimumWidth = width;
        presenter.PreferredMinimumHeight = height;
    }

    private void AppWindow_Closing(
        AppWindow sender,
        AppWindowClosingEventArgs args)
    {
        // Second pass: shutdown work is finished, let the window close.
        if (_isShutdownComplete)
            return;

        // Hold the window open until the async shutdown work is done,
        // otherwise the process can exit mid-save.
        args.Cancel = true;
        SaveAndClose();
    }

    /// <summary>Finishes the shutdown work, then closes the window and with it the app.</summary>
    private async void SaveAndClose()
    {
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
            ServiceLocator.OverlayController.DimmingChanged -= UpdateRunToggleButton;
            _placement.Stop();
            await ServiceLocator.Settings.SaveNowAsync();

            // Closed while picking a hotkey: the overlay keeps running and needs its hotkeys back.
            while (ServiceLocator.OverlayController.HotkeysSuspended)
                await ServiceLocator.OverlayController.ResumeHotkeysAsync();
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

    // Reads the state when it runs, so the last of several changes always wins.
    private void UpdateRunToggleButton()
        => DispatcherQueue.TryEnqueue(() => SetFocaRunToggleButtonState(ServiceLocator.OverlayController.IsDimming));

    // A second overlay exits right away, so this is safe when one is already running.
    private static async void StartDimmingOnOpen()
    {
        try
        {
            if (!await ServiceLocator.OverlayController.TryLaunchOverlay())
                Log.Warning("Couldn't start the overlay on open.");
        }
        catch (Exception ex)
        {
            Log.Error($"Failed to start the overlay on open: {ex}");
        }
    }

    private async void FocaRunToggleButton_Click(object sender, RoutedEventArgs e)
    {
        try
        {
            var overlay = ServiceLocator.OverlayController;

            // Not closing a running overlay, because it would forget the layers.
            bool result = overlay.IsConnected
                ? await overlay.SetDimmingAsync(!overlay.IsDimming)
                : await overlay.TryLaunchOverlay();

            Log.Debug($"Toggle overlay result: {result}");
            // No manual state update: the DimmingChanged event does it.
        }
        catch (Exception ex)
        {
            Log.Error($"Failed to toggle overlay: {ex}");
        }
    }

    /// <param name="pageTypeName">The full name of the page class, as in the Tag of a menu item.</param>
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

    private void SetFocaRunToggleButtonState(bool isDimming)
    {
        if (_isAppWindowClosing)
            return;

        var l = Localizer.Get();

        if (isDimming)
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
}
