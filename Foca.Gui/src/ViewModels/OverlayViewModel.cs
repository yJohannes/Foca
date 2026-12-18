using System;
using CommunityToolkit.Mvvm.ComponentModel;
using Windows.UI;

using Foca.Helpers;
using Foca.Services;
using Foca.Settings;

namespace Foca.ViewModels;

/// <summary>How the overlay looks and behaves. Every change is saved and sent to the overlay right away.</summary>
public sealed partial class OverlayViewModel : ObservableObject
{
    private readonly ISettingsWriter _writer;

    // The opacities are doubles because that is what a Slider binds to.
    [ObservableProperty]
    private double _overlayOpacity;

    [ObservableProperty]
    private double _acrylicOpacity;

    [ObservableProperty]
    private BackdropMaterial _backdropMaterial;

    [ObservableProperty]
    private Mode _theme;

    [ObservableProperty]
    private Color _lightModeColor;

    [ObservableProperty]
    private Color _darkModeColor;

    [ObservableProperty]
    private bool _clickThrough;

    public OverlayViewModel(OverlaySettings settings, ISettingsWriter writer)
    {
        _writer = writer;

        // Set the fields, not the properties: loading the values is not a change to save.
        _overlayOpacity = settings.OverlayOpacity;
        _acrylicOpacity = settings.AcrylicOpacity;
        _backdropMaterial = settings.BackdropMaterial;
        _theme = settings.Theme;
        _lightModeColor = HexColor.Parse(settings.LightModeColor);
        _darkModeColor = HexColor.Parse(settings.DarkModeColor);
        _clickThrough = settings.ClickThrough;
    }

    partial void OnOverlayOpacityChanged(double value) => Update(o => o.OverlayOpacity = (int)value);

    partial void OnAcrylicOpacityChanged(double value) => Update(o => o.AcrylicOpacity = (int)value);

    partial void OnBackdropMaterialChanged(BackdropMaterial value) => Update(o => o.BackdropMaterial = value);

    partial void OnThemeChanged(Mode value) => Update(o => o.Theme = value);

    partial void OnLightModeColorChanged(Color value) => Update(o => o.LightModeColor = HexColor.Format(value));

    partial void OnDarkModeColorChanged(Color value) => Update(o => o.DarkModeColor = HexColor.Format(value));

    partial void OnClickThroughChanged(bool value) => Update(o => o.ClickThrough = value);

    private async void Update(Action<OverlaySettingsPatch> patch)
        => await _writer.SaveAndSendOverlayPatch(patch);
}
