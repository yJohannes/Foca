using CommunityToolkit.Mvvm.ComponentModel;
using Windows.UI;

using Foca.Helpers;
using Foca.Settings;

namespace Foca.ViewModels;

/// <summary>How the overlay looks and behaves. Every change is saved and sent to the overlay right away.</summary>
public sealed partial class OverlayViewModel : ObservableObject
{
    private readonly SettingsService _settings;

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

    public OverlayViewModel(SettingsService settings)
    {
        _settings = settings;
        var overlay = settings.Current.Overlay;

        // Set the fields, not the properties: loading the values is not a change to save.
        _overlayOpacity = overlay.OverlayOpacity;
        _acrylicOpacity = overlay.AcrylicOpacity;
        _backdropMaterial = overlay.BackdropMaterial;
        _theme = overlay.Theme;
        _lightModeColor = HexColor.Parse(overlay.LightModeColor);
        _darkModeColor = HexColor.Parse(overlay.DarkModeColor);
        _clickThrough = overlay.ClickThrough;
    }

    partial void OnOverlayOpacityChanged(double value) => _settings.UpdateOverlay(o => o.OverlayOpacity = (int)value);

    partial void OnAcrylicOpacityChanged(double value) => _settings.UpdateOverlay(o => o.AcrylicOpacity = (int)value);

    partial void OnBackdropMaterialChanged(BackdropMaterial value) => _settings.UpdateOverlay(o => o.BackdropMaterial = value);

    partial void OnThemeChanged(Mode value) => _settings.UpdateOverlay(o => o.Theme = value);

    partial void OnLightModeColorChanged(Color value) => _settings.UpdateOverlay(o => o.LightModeColor = HexColor.Format(value));

    partial void OnDarkModeColorChanged(Color value) => _settings.UpdateOverlay(o => o.DarkModeColor = HexColor.Format(value));

    partial void OnClickThroughChanged(bool value) => _settings.UpdateOverlay(o => o.ClickThrough = value);
}
