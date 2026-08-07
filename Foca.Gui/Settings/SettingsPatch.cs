namespace Foca.Settings;

public enum Theme
{
    Light,
    Dark,
    System
}

public enum BackdropMaterial
{
    Acrylic = 0,
    DwmBlur = 1,
    Opaque = 2
}

public sealed class OverlaySettingsPatch
{
    public BackdropMaterial? BackdropMaterial { get; set; }

    public int? AcrylicOpacity { get; set; }
    public int? OverlayOpacity { get; set; }

    public Theme? Theme { get; set; }

    public string? DarkModeColor { get; set; }
    public string? LightModeColor { get; set; }

    public bool? ClickThrough { get; set; }
}

public sealed class HotkeyPatch
{
    public bool? Ctrl { get; set; }
    public bool? Shift { get; set; }
    public bool? Alt { get; set; }
    public bool? Win { get; set; }

    public string? Key { get; set; }
}

public sealed class HotkeySettingsPatch
{
    public HotkeyPatch? Quit { get; set; }
    public HotkeyPatch? ToggleOverlay { get; set; }
    public HotkeyPatch? ToggleClickThrough { get; set; }
}

public sealed class SystemSettingsPatch
{
    public HotkeySettingsPatch? Hotkeys { get; set; }

    public string? Language { get; set; }
    public Theme? Theme { get; set; }

    public bool? LaunchOnStartup { get; set; }
    public bool? AutoCheckForUpdates { get; set; }
    public bool? AutoUpdate { get; set; }
}

public sealed class WindowSettingsPatch
{
    public int? X { get; set; }
    public int? Y { get; set; }

    public int? Width { get; set; }
    public int? Height { get; set; }
}

public sealed class SettingsPatch
{
    public OverlaySettingsPatch? Overlay { get; set; }
    public SystemSettingsPatch? System { get; set; }
    public WindowSettingsPatch? Window { get; set; }
}