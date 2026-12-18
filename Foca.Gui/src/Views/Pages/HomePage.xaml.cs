using CommunityToolkit.WinUI.Controls;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;

namespace Foca.Views.Pages;

public sealed partial class HomePage : Page
{
    public HomePage()
    {
        InitializeComponent();
    }

    private void DashboardItemClicked(object sender, RoutedEventArgs e)
        => App.MainWindowStatic.NavigateTo((string)((SettingsCard)sender).Tag);
}
