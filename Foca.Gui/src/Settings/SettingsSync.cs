using System;

namespace Foca.Settings;

public static class SettingsSync
{
    public static void Apply(AppSettings settings, SettingsPatch patch)
    {
        if (patch.Overlay is not null)
            Apply(settings.Overlay, patch.Overlay);

        if (patch.System is not null)
            Apply(settings.System, patch.System);

        if (patch.Window is not null)
            Apply(settings.Window, patch.Window);
    }

    private static void Apply(OverlaySettings settings, OverlaySettingsPatch patch)
    {
        ApplyIfPresent(patch.BackdropMaterial, v => settings.BackdropMaterial = v);
        ApplyIfPresent(patch.AcrylicOpacity, v => settings.AcrylicOpacity = v);
        ApplyIfPresent(patch.OverlayOpacity, v => settings.OverlayOpacity = v);
        ApplyIfPresent(patch.Theme, v => settings.Theme = v);
        ApplyIfPresent(patch.DarkModeColor, v => settings.DarkModeColor = v);
        ApplyIfPresent(patch.LightModeColor, v => settings.LightModeColor = v);
        ApplyIfPresent(patch.ClickThrough, v => settings.ClickThrough = v);

        if (patch.UndimmedScreens is { } undimmedScreens)
            settings.UndimmedScreens = undimmedScreens;
    }

    private static void Apply(SystemSettings settings, SystemSettingsPatch patch)
    {
        if (patch.Hotkeys is not null)
            Apply(settings.Hotkeys, patch.Hotkeys);

        ApplyIfPresent(patch.Language, v => settings.Language = v);
        ApplyIfPresent(patch.Theme, v => settings.Theme = v);
        ApplyIfPresent(patch.LaunchOnStartup, v => settings.LaunchOnStartup = v);
        ApplyIfPresent(patch.AutoCheckForUpdates, v => settings.AutoCheckForUpdates = v);
        ApplyIfPresent(patch.AutoUpdate, v => settings.AutoUpdate = v);
    }

    private static void Apply(WindowSettings settings, WindowSettingsPatch patch)
    {
        ApplyIfPresent(patch.X, v => settings.X = v);
        ApplyIfPresent(patch.Y, v => settings.Y = v);
        ApplyIfPresent(patch.Width, v => settings.Width = v);
        ApplyIfPresent(patch.Height, v => settings.Height = v);
    }

    private static void Apply(HotkeySettings settings, HotkeySettingsPatch patch)
    {
        if (patch.Quit is { } quit)
            settings.Quit = quit.Value;

        if (patch.ToggleOverlay is { } toggleOverlay)
            settings.ToggleOverlay = toggleOverlay.Value;

        if (patch.ToggleClickThrough is { } toggleClickThrough)
            settings.ToggleClickThrough = toggleClickThrough.Value;
    }

    private static void ApplyIfPresent<T>(T? value, Action<T> apply) where T : struct
    {
        if (value.HasValue)
            apply(value.Value);
    }

    private static void ApplyIfPresent(string? value, Action<string> apply)
    {
        if (value is not null)
            apply(value);
    }
}
