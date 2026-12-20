using Microsoft.UI.Windowing;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;

using Foca.Interop;
using Foca.Services;
using Foca.ViewModels;

namespace Foca.Views.Pages;

public sealed partial class OverlayPage : Page
{
    private DisplayAreaWatcher? _screenWatcher;
    private int _screenUpdates;

    public OverlayViewModel ViewModel { get; } = new(ServiceLocator.Settings, new LocalizationService());

    public OverlayPage()
    {
        InitializeComponent();

        Loaded += OverlayPage_Loaded;
        Unloaded += OverlayPage_Unloaded;
    }

    private void OverlayPage_Loaded(object sender, RoutedEventArgs e)
    {
        UpdateScreens();

        _screenWatcher = DisplayArea.CreateWatcher();
        _screenWatcher.Added += ScreenWatcher_Changed;
        _screenWatcher.Updated += ScreenWatcher_Changed;
        _screenWatcher.Removed += ScreenWatcher_Changed;
        _screenWatcher.Start();
    }

    private void OverlayPage_Unloaded(object sender, RoutedEventArgs e)
    {
        _screenWatcher?.Stop();
        _screenWatcher = null;
    }

    private void ScreenWatcher_Changed(DisplayAreaWatcher sender, DisplayArea args)
        => DispatcherQueue.TryEnqueue(UpdateScreens);

    private async void UpdateScreens()
    {
        int update = ++_screenUpdates;
        var screens = await Screens.GetAsync();

        // Several updates can run at the same time. Only the newest one is right.
        if (update == _screenUpdates)
            ViewModel.SetScreens(screens);
    }
}
