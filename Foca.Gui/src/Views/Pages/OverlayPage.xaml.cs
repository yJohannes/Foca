using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Controls.Primitives;
using Microsoft.UI.Xaml.Media;
using Windows.UI;

using Foca.Services;
using Foca.Settings;


namespace Foca.Views.Pages;


public sealed partial class OverlayPage : Page
{
    public OverlayPage()
    {
        InitializeComponent();

        var s = ServiceLocator.Settings;
        OverlayOpacitySlider.Value = s.Overlay.OverlayOpacity;
        AcrylicStrengthSlider.Value = s.Overlay.AcrylicOpacity;

        var material = s.Overlay.BackdropMaterial;

        BackdropOpaqueButton.IsChecked = material == BackdropMaterial.Opaque;
        BackdropAcrylicButton.IsChecked = material == BackdropMaterial.Acrylic;
        BackdropBlurButton.IsChecked = material == BackdropMaterial.DwmBlur;

        var theme = s.Overlay.Theme;

        SystemButton.IsChecked = theme == Mode.System;
        LightButton.IsChecked = theme == Mode.Light;
        DarkButton.IsChecked = theme == Mode.Dark;

        OverlayColorPickerLight.Color = ColorHelper.ColorFromHex(s.Overlay.LightModeColor);
        OverlayColorPickerDark.Color = ColorHelper.ColorFromHex(s.Overlay.DarkModeColor);

        UseClickthroughSwitch.IsOn = s.Overlay.ClickThrough;
    }


    private async void ThemeButton_Click(object sender, RoutedEventArgs e)
    {
        var button = (ToggleButton)sender;

        SystemButton.IsChecked = button == SystemButton;
        LightButton.IsChecked = button == LightButton;
        DarkButton.IsChecked = button == DarkButton;


        if (button == SystemButton)
            await ServiceLocator.OverlayController.SaveAndSendOverlayPatch(o => o.Theme = Mode.System);
        else if (button == LightButton)
            await ServiceLocator.OverlayController.SaveAndSendOverlayPatch(o => o.Theme = Mode.Light);
        else
            await ServiceLocator.OverlayController.SaveAndSendOverlayPatch(o => o.Theme = Mode.Dark);
    
    }

    private async void BackdropMaterialButton_Click(object sender, RoutedEventArgs e)
    {
        var button = (ToggleButton)sender;

        BackdropBlurButton.IsChecked = button == BackdropBlurButton;
        BackdropAcrylicButton.IsChecked = button == BackdropAcrylicButton;
        BackdropOpaqueButton.IsChecked = button == BackdropOpaqueButton;

        if (button == BackdropBlurButton)
            await ServiceLocator.OverlayController.SaveAndSendOverlayPatch(o => o.BackdropMaterial = BackdropMaterial.DwmBlur);
        else if (button == BackdropAcrylicButton)
            await ServiceLocator.OverlayController.SaveAndSendOverlayPatch(o => o.BackdropMaterial = BackdropMaterial.Acrylic);
        else
            await ServiceLocator.OverlayController.SaveAndSendOverlayPatch(o => o.BackdropMaterial = BackdropMaterial.Opaque);
    }

    private async void UseClickthroughSwitch_Toggled(object? sender, RoutedEventArgs e)
    {
        await ServiceLocator.OverlayController.SaveAndSendOverlayPatch(o => o.ClickThrough = UseClickthroughSwitch.IsOn);
    }

    private async void OverlayColorPickerDark_ColorChanged(object sender, ColorChangedEventArgs e)
    {
        var color = e.NewColor;
        var darkBrush = new SolidColorBrush(color);

        DarkColorPreview.BorderBrush = darkBrush;
        DarkColorPreview.Background = darkBrush;

        await ServiceLocator.OverlayController.SaveAndSendOverlayPatch(
            o => o.DarkModeColor = ToRgbHex(color));
    }

    private async void OverlayColorPickerLight_ColorChanged(object sender, ColorChangedEventArgs e)
    {
        var color = e.NewColor;
        var lightBrush = new SolidColorBrush(color);

        LightColorPreview.BorderBrush = lightBrush;
        LightColorPreview.Background = lightBrush;

        await ServiceLocator.OverlayController.SaveAndSendOverlayPatch(
            o => o.LightModeColor = ToRgbHex(color));
    }

    private async void OverlayOpacitySlider_ValueChanged(object sender, RangeBaseValueChangedEventArgs e)
    {
        await ServiceLocator.OverlayController.SaveAndSendOverlayPatch(o => o.OverlayOpacity = (byte)e.NewValue);
    }

    private async void AcrylicStrengthSlider_ValueChanged(object sender, RangeBaseValueChangedEventArgs e)
    {
        await ServiceLocator.OverlayController.SaveAndSendOverlayPatch(o => o.AcrylicOpacity = (byte)e.NewValue);
    }

    private static string ToRgbHex(Color color)
    {
        return $"#{color.R:X2}{color.G:X2}{color.B:X2}";
    }
}
