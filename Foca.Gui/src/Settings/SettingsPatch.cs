namespace Foca.Settings;

public sealed class OverlaySettingsPatch
{
    public BackdropMaterial? BackdropMaterial { get; set; }

    public int? AcrylicOpacity { get; set; }
    public int? OverlayOpacity { get; set; }

    public Mode? Theme { get; set; }

    public string? DarkModeColor { get; set; }
    public string? LightModeColor { get; set; }

    public bool? ClickThrough { get; set; }
}

public sealed class HotkeySettingsPatch
{
    // null            = leave unchanged
    // Optional(null)  = remove the hotkey
    // Optional(hk)    = replace the hotkey
    public Optional<Hotkey?>? Quit { get; set; }
    public Optional<Hotkey?>? ToggleOverlay { get; set; }
    public Optional<Hotkey?>? ToggleClickThrough { get; set; }
}

public sealed class SystemSettingsPatch
{
    public HotkeySettingsPatch? Hotkeys { get; set; }

    public string? Language { get; set; }
    public Mode? Theme { get; set; }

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
