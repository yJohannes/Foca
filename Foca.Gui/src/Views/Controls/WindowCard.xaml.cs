using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;

using Foca.Models;

namespace Foca.Views.Controls;

/// <summary>Shows the icon, app name and title of a window.</summary>
public sealed partial class WindowCard : UserControl
{
    public static readonly DependencyProperty WindowProperty = DependencyProperty.Register(
        nameof(Window),
        typeof(WindowItem),
        typeof(WindowCard),
        new PropertyMetadata(null));

    public WindowCard()
    {
        InitializeComponent();
    }

    public WindowItem? Window
    {
        get => (WindowItem?)GetValue(WindowProperty);
        set => SetValue(WindowProperty, value);
    }
}
