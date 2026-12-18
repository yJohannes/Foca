using System;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Controls.Primitives;
using Windows.UI;

using Foca.Ipc;
using Foca.Services;
using Foca.Settings;

namespace Foca.Views.Pages;

/// <summary>How the overlay looks and behaves.</summary>
public sealed partial class OverlayPage : Page
{
    private readonly OverlayController _overlay = ServiceLocator.OverlayController;
    public OverlayPage()
    {
        InitializeComponent();

        var settings = ServiceLocator.Settings.Overlay;

        OverlayOpacitySlider.Value = settings.OverlayOpacity;
        AcrylicStrengthSlider.Value = settings.AcrylicOpacity;

        BackdropMaterialButtons.SelectedValue = settings.BackdropMaterial.ToString();
        ThemeButtons.SelectedValue = settings.Theme.ToString();

        OverlayColorPickerLight.Color = ColorHelper.ColorFromHex(s.Overlay.LightModeColor);
        OverlayColorPickerDark.Color = ColorHelper.ColorFromHex(s.Overlay.DarkModeColor);

        UseClickthroughSwitch.IsOn = settings.ClickThrough;
    }

    private async void OverlayOpacitySlider_ValueChanged(object sender, RangeBaseValueChangedEventArgs e)
        => await _overlay.SaveAndSendOverlayPatch(o => o.OverlayOpacity = (byte)e.NewValue);

    private async void AcrylicStrengthSlider_ValueChanged(object sender, RangeBaseValueChangedEventArgs e)
        => await _overlay.SaveAndSendOverlayPatch(o => o.AcrylicOpacity = (byte)e.NewValue);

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
