using System;
using System.Collections.Generic;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Media;
using Windows.ApplicationModel;
using Windows.System;

using Foca.Helpers;
using Foca.Models;
using Foca.Services;

namespace Foca.Views.Pages;

public sealed partial class AboutPage : Page
{
    private readonly ILocalizationService _localization = new LocalizationService();

    public IReadOnlyList<Library> Libraries { get; } = Services.Libraries.Load(AppContext.BaseDirectory);

    public AboutPage()
    {
        InitializeComponent();

        VersionText.Text = $"{_localization.GetLocalizedString("/AboutPage/Version")} {GetAppVersion()}";
    }

    private static string GetAppVersion()
    {
        if (RuntimeHelper.IsPackaged)
        {
            var version = Package.Current.Id.Version;
            return $"{version.Major}.{version.Minor}.{version.Build}";
        }

        return typeof(AboutPage).Assembly.GetName().Version?.ToString(3) ?? "";
    }

    private async void LibraryButton_Click(object sender, RoutedEventArgs e)
    {
        var library = (Library)((Button)sender).Tag;

        var dialog = new ContentDialog
        {
            XamlRoot = XamlRoot,
            RequestedTheme = ActualTheme,
            Title = library.Name,
            Content = new ScrollViewer
            {
                Content = new TextBlock
                {
                    // The lines are up to 80 characters long, so use a small font to fit them.
                    Text = library.LicenseText,
                    FontFamily = new FontFamily("Consolas"),
                    FontSize = 11,
                    IsTextSelectionEnabled = true,
                    TextWrapping = TextWrapping.Wrap,
                    Margin = new Thickness(0, 0, 16, 0)
                }
            },
            CloseButtonText = _localization.GetLocalizedString("/AboutPage/CloseButton"),
            DefaultButton = ContentDialogButton.Close
        };

        if (library.Website is not null)
            dialog.PrimaryButtonText = _localization.GetLocalizedString("/AboutPage/WebsiteButton");

        dialog.Resources["ContentDialogMaxWidth"] = 700.0;

        if (await dialog.ShowAsync() == ContentDialogResult.Primary)
            await Launcher.LaunchUriAsync(new Uri(library.Website!));
    }
}
