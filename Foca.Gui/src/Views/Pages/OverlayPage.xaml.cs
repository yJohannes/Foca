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

        LightColorPicker.Color = ColorHelper.ColorFromHex(settings.LightModeColor);
        DarkColorPicker.Color = ColorHelper.ColorFromHex(settings.DarkModeColor);

        UseClickthroughSwitch.IsOn = settings.ClickThrough;
    }

    private async void OverlayOpacitySlider_ValueChanged(object sender, RangeBaseValueChangedEventArgs e)
        => await _overlay.SaveAndSendOverlayPatch(o => o.OverlayOpacity = (byte)e.NewValue);

    private async void AcrylicStrengthSlider_ValueChanged(object sender, RangeBaseValueChangedEventArgs e)
        => await _overlay.SaveAndSendOverlayPatch(o => o.AcrylicOpacity = (byte)e.NewValue);

    private async void BackdropMaterialButtons_SelectionChanged(object? sender, string value)
        => await _overlay.SaveAndSendOverlayPatch(o => o.BackdropMaterial = Enum.Parse<BackdropMaterial>(value));

    private async void ThemeButtons_SelectionChanged(object? sender, string value)
        => await _overlay.SaveAndSendOverlayPatch(o => o.Theme = Enum.Parse<Mode>(value));

    private async void LightColorPicker_ColorChanged(object? sender, Color color)
        => await _overlay.SaveAndSendOverlayPatch(o => o.LightModeColor = ToRgbHex(color));

    private async void DarkColorPicker_ColorChanged(object? sender, Color color)
        => await _overlay.SaveAndSendOverlayPatch(o => o.DarkModeColor = ToRgbHex(color));

    private async void UseClickthroughSwitch_Toggled(object sender, RoutedEventArgs e)
        => await _overlay.SaveAndSendOverlayPatch(o => o.ClickThrough = UseClickthroughSwitch.IsOn);

    private static string ToRgbHex(Color color) => $"#{color.R:X2}{color.G:X2}{color.B:X2}";
}
