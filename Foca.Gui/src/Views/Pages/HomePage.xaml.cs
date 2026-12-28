using CommunityToolkit.WinUI.Controls;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;

using Foca.Services;
using Foca.Settings;
using Foca.Views.Controls;

namespace Foca.Views.Pages;

public sealed partial class HomePage : Page
{
    public HomePage()
    {
        InitializeComponent();

        var localization = new LocalizationService();
        var settings = ServiceLocator.Settings.Current.System;
        var hotkeys = settings.Hotkeys;

        GettingStartedExpander.Visibility = settings.ShowGettingStarted ? Visibility.Visible : Visibility.Collapsed;

        LeftClickKeys.Show("Ctrl", "Shift", localization.GetLocalizedString("/HomePage/LeftClick"));
        RightClickKeys.Show("Ctrl", "Shift", localization.GetLocalizedString("/HomePage/RightClick"));
        ShowHotkey(ToggleLayerKeys, ToggleLayerText, hotkeys.ToggleLayer);
        ShowHotkey(ToggleOverlayKeys, ToggleOverlayText, hotkeys.ToggleOverlay);
        ShowHotkey(QuitOverlayKeys, QuitOverlayText, hotkeys.Quit);
    }

    /// <summary>Hides the row if the user has removed the hotkey.</summary>
    private static void ShowHotkey(KeyCaps keys, TextBlock text, Hotkey? hotkey)
    {
        keys.Visibility = text.Visibility = hotkey is null ? Visibility.Collapsed : Visibility.Visible;

        if (hotkey is not null)
            keys.Show(hotkey.GetKeyNames());
    }

    private void HideGettingStartedLink_Click(object sender, RoutedEventArgs e)
        => App.MainWindowStatic.NavigateTo((string)((HyperlinkButton)sender).Tag);

    private void DashboardItemClicked(object sender, RoutedEventArgs e)
        => App.MainWindowStatic.NavigateTo((string)((SettingsCard)sender).Tag);
}
