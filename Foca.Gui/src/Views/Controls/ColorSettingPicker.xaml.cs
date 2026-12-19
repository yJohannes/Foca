using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Media;
using Windows.UI;

namespace Foca.Views.Controls;

/// <summary>A button that opens a color picker, with a preview of the chosen color next to it.</summary>
public sealed partial class ColorSettingPicker : UserControl
{
    public static readonly DependencyProperty ColorProperty = DependencyProperty.Register(
        nameof(Color),
        typeof(Color),
        typeof(ColorSettingPicker),
        new PropertyMetadata(default(Color), (picker, _) => ((ColorSettingPicker)picker).ShowColor()));

    public ColorSettingPicker()
    {
        InitializeComponent();
    }

    public Color Color
    {
        get => (Color)GetValue(ColorProperty);
        set => SetValue(ColorProperty, value);
    }

    private void ShowColor()
    {
        var brush = new SolidColorBrush(Color);
        Preview.Background = brush;
        Preview.BorderBrush = brush;

        Picker.Color = Color;
    }

    private void Picker_ColorChanged(ColorPicker sender, ColorChangedEventArgs args)
    {
        Color = args.NewColor;
    }
}
