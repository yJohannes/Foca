using System.Linq;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Documents;

using Foca.Ipc;
using Foca.Services;
using Foca.ViewModels;
using Foca.Views.Controls;

namespace Foca.Views.Pages;

public sealed partial class SystemPage : Page
{
    private readonly OverlayController _overlay = ServiceLocator.OverlayController;

    private readonly HotkeyPicker[] _hotkeyPickers;

    public SystemViewModel ViewModel { get; } = new(
        ServiceLocator.Settings,
        new StartupService(),
        new DialogService(App.MainWindowStatic),
        new LocalizationService(),
        App.MainWindowStatic);

    public SystemPage()
    {
        InitializeComponent();

        _hotkeyPickers = [VisibilityHotkeyPicker, LayerHotkeyPicker, QuitHotkeyPicker];

        foreach (var picker in _hotkeyPickers)
            ConfigureHotkeyPicker(picker);

        Loaded += SystemPage_Loaded;
        Unloaded += SystemPage_Unloaded;
    }

    private async void SystemPage_Loaded(object sender, RoutedEventArgs e)
    {
        App.MainWindowStatic.Activated += MainWindow_Activated;

        await ViewModel.LoadStartupStateAsync();
    }

    private void SystemPage_Unloaded(object sender, RoutedEventArgs e)
        => App.MainWindowStatic.Activated -= MainWindow_Activated;

    // A Hyperlink has no Command property to bind.
    private void StartupAppsHyperlink_Click(Hyperlink sender, HyperlinkClickEventArgs args)
        => ViewModel.OpenStartupAppsCommand.Execute(null);

    private void ConfigureHotkeyPicker(HotkeyPicker picker)
    {
        picker.IsUsedElsewhere = hotkey => _hotkeyPickers.Any(other => other != picker && other.Hotkey == hotkey);

        // Otherwise pressing a hotkey that is in use would trigger the overlay instead of being picked.
        picker.CaptureStarted += async (_, _) => await _overlay.SuspendHotkeysAsync();
        picker.CaptureEnded += async (_, _) => await _overlay.ResumeHotkeysAsync();
    }

    // The hotkeys must work again when the user switches to another window while picking.
    private void MainWindow_Activated(object sender, WindowActivatedEventArgs args)
    {
        if (args.WindowActivationState != WindowActivationState.Deactivated)
            return;

        foreach (var picker in _hotkeyPickers)
            picker.CancelCapture();
    }
}
