using System.Collections.Generic;
using System.Collections.ObjectModel;
using System.Linq;
using CommunityToolkit.Mvvm.ComponentModel;
using Windows.UI;

using Foca.Helpers;
using Foca.Models;
using Foca.Services;
using Foca.Settings;

namespace Foca.ViewModels;

/// <summary>How the overlay looks and behaves. Every change is saved and sent to the overlay right away.</summary>
public sealed partial class OverlayViewModel : ObservableObject
{
    private readonly SettingsService _settings;
    private readonly ILocalizationService _localization;

    private IReadOnlyList<Screen> _screens = [];

    // The opacities are doubles because that is what a Slider binds to.
    [ObservableProperty]
    private double _overlayOpacity;

    [ObservableProperty]
    private double _acrylicOpacity;

    [ObservableProperty]
    [NotifyPropertyChangedFor(nameof(IsAcrylic))]
    private BackdropMaterial _backdropMaterial;

    [ObservableProperty]
    private Mode _theme;

    [ObservableProperty]
    private Color _lightModeColor;

    [ObservableProperty]
    private Color _darkModeColor;

    [ObservableProperty]
    private bool _clickThrough;

    [ObservableProperty]
    private bool _fade;

    public OverlayViewModel(SettingsService settings, ILocalizationService localization)
    {
        _settings = settings;
        _localization = localization;
        var overlay = settings.Current.Overlay;

        // Set the fields, not the properties: loading the values is not a change to save.
        _overlayOpacity = overlay.OverlayOpacity;
        _acrylicOpacity = overlay.AcrylicOpacity;
        _backdropMaterial = overlay.BackdropMaterial;
        _theme = overlay.Theme;
        _lightModeColor = HexColor.Parse(overlay.LightModeColor);
        _darkModeColor = HexColor.Parse(overlay.DarkModeColor);
        _clickThrough = overlay.ClickThrough;
        _fade = overlay.Fade;
    }

    /// <summary>The other materials don't use <see cref="AcrylicOpacity"/>.</summary>
    public bool IsAcrylic => BackdropMaterial == BackdropMaterial.Acrylic;

    /// <summary>Empty until <see cref="SetScreens"/> is called.</summary>
    public ObservableCollection<ScreenViewModel> Screens { get; } = [];

    /// <summary>Call this with the connected screens, and again when they may have changed.</summary>
    public void SetScreens(IReadOnlyList<Screen> screens)
    {
        // Otherwise the list would flicker, and a switch would lose the keyboard focus.
        if (screens.SequenceEqual(_screens))
            return;

        _screens = screens;
        Screens.Clear();

        foreach (var screen in screens)
        {
            Screens.Add(new ScreenViewModel(
                GetName(screen),
                GetDetails(screen),
                isDimmed: !_settings.Current.Overlay.UndimmedScreens.Contains(screen.Id),
                onIsDimmedChanged: isDimmed => SetDimmed(screen.Id, isDimmed)));
        }
    }

    private string GetName(Screen screen)
        => screen.Name ?? GetText(screen.IsBuiltIn ? "BuiltInScreen" : "UnknownScreen");

    private string GetDetails(Screen screen)
    {
        string size = $"{screen.Width} \u00D7 {screen.Height}";
        return screen.IsMain ? $"{size}, {GetText("MainScreen")}" : size;
    }

    private string GetText(string name) => _localization.GetLocalizedString("/OverlayPage/" + name);

    private void SetDimmed(string screenId, bool isDimmed)
    {
        // Keeps the screens that aren't connected now, so they are remembered.
        var undimmed = _settings.Current.Overlay.UndimmedScreens.Where(id => id != screenId);

        _settings.UpdateOverlay(o => o.UndimmedScreens = isDimmed ? [.. undimmed] : [.. undimmed, screenId]);
    }

    partial void OnOverlayOpacityChanged(double value) => _settings.UpdateOverlay(o => o.OverlayOpacity = (int)value);

    partial void OnAcrylicOpacityChanged(double value) => _settings.UpdateOverlay(o => o.AcrylicOpacity = (int)value);

    partial void OnBackdropMaterialChanged(BackdropMaterial value) => _settings.UpdateOverlay(o => o.BackdropMaterial = value);

    partial void OnThemeChanged(Mode value) => _settings.UpdateOverlay(o => o.Theme = value);

    partial void OnLightModeColorChanged(Color value) => _settings.UpdateOverlay(o => o.LightModeColor = HexColor.Format(value));

    partial void OnDarkModeColorChanged(Color value) => _settings.UpdateOverlay(o => o.DarkModeColor = HexColor.Format(value));

    partial void OnClickThroughChanged(bool value) => _settings.UpdateOverlay(o => o.ClickThrough = value);

    partial void OnFadeChanged(bool value) => _settings.UpdateOverlay(o => o.Fade = value);
}
