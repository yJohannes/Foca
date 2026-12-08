using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices.WindowsRuntime;
using CommunityToolkit.WinUI.Controls;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Controls.Primitives;
using Microsoft.UI.Xaml.Data;
using Microsoft.UI.Xaml.Input;
using Microsoft.UI.Xaml.Media;
using Microsoft.UI.Xaml.Navigation;
using Windows.Foundation;
using Windows.Foundation.Collections;


namespace Foca.Views.Pages;

/// <summary>
/// An empty page that can be used on its own or navigated to within a Frame.
/// </summary>
public sealed partial class HomePage : Page
{
    
    public HomePage()
    {
        InitializeComponent();
    }

    private void DashboardItemClicked(object sender, RoutedEventArgs e)
    {
        var card = (SettingsCard)sender;

        var app = (App)Application.Current;
        app.MainWindow.NavigateTo((string)card.Tag);

        //app.MainWindow.NavigateTo(card.Tag?.ToString());
    }

}
