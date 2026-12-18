using Microsoft.UI.Xaml.Controls;

using Foca.Services;
using Foca.ViewModels;

namespace Foca.Views.Pages;

public sealed partial class OverlayPage : Page
{
    public OverlayViewModel ViewModel { get; } = new(ServiceLocator.Settings.Overlay, ServiceLocator.OverlayController);

    public OverlayPage()
    {
        InitializeComponent();
    }
}
