using System.Collections.Generic;
using System.Text.Json.Serialization;
using Windows.System;

namespace Foca.Settings;

public enum Mode : byte
{
    Light = 0,
    Dark = 1,
    System = 2
}

public enum BackdropMaterial
{
    Acrylic = 0,
    DwmBlur = 1,
    Opaque = 2
}

public sealed class OverlaySettings
{
    public BackdropMaterial BackdropMaterial { get; set; } = BackdropMaterial.Opaque;

    public int AcrylicOpacity { get; set; } = 50;

    public int OverlayOpacity { get; set; } = 30;

    public Mode Theme { get; set; } = Mode.System;

    public string DarkModeColor { get; set; } = "#000000";

    public string LightModeColor { get; set; } = "#000000";

    public bool ClickThrough { get; set; } = true;

    /// <summary>Fade when the dimming turns on or off.</summary>
    public bool Fade { get; set; } = true;

    /// <summary>See <see cref="Models.Screen.Id"/>. A list of what not to dim, so a new screen is dimmed.</summary>
    public List<string> UndimmedScreens { get; set => field = value ?? []; } = [];
}

public sealed class HotkeySettings
{
    // null = no hotkey assigned. Always written so a cleared hotkey
    // isn't replaced by the default on the next load.

    [JsonIgnore(Condition = JsonIgnoreCondition.Never)]
    public Hotkey? Quit { get; set; } = new()
    {
        Ctrl = true,
        Alt = true,
        Key = VirtualKey.Q
    };

    [JsonIgnore(Condition = JsonIgnoreCondition.Never)]
    public Hotkey? ToggleOverlay { get; set; } = new()
    {
        Ctrl = true,
        Alt = true,
        Key = VirtualKey.T
    };

    // Not assigned by default, because every hotkey takes a key combination away from other programs.
    [JsonIgnore(Condition = JsonIgnoreCondition.Never)]
    public Hotkey? ToggleLayer { get; set; }

    [JsonIgnore(Condition = JsonIgnoreCondition.Never)]
    public Hotkey? ToggleClickThrough { get; set; } = new()
    {
        Ctrl = true,
        Alt = true,
        Key = VirtualKey.K
    };
}

public sealed class SystemSettings
{
    public HotkeySettings Hotkeys { get; set; } = new();

    public string Language { get; set; } = "en-US";

    public Mode Theme { get; set; } = Mode.System;

    public bool LaunchOnStartup { get; set; } = false;

    /// <summary>The guide on the home page.</summary>
    public bool ShowGettingStarted { get; set; } = true;

    /// <summary>Starts the overlay when the settings app opens, if it isn't running yet.</summary>
    public bool StartDimmingOnOpen { get; set; } = true;
}

public sealed class WindowSettings
{
    public int X { get; set; } = -1;

    public int Y { get; set; } = -1;

    public int Width { get; set; } = 1040;

    public int Height { get; set; } = 1280;
}

public sealed class AppSettings
{
    public string Version { get; set; } = "1.0.0";

    public OverlaySettings Overlay { get; set; } = new();

    public SystemSettings System { get; set; } = new();

    public WindowSettings Window { get; set; } = new();
}
