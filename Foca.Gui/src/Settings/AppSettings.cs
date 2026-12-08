using System;
using System.Text.Json;
using System.Text.Json.Serialization;
using Windows.System;
using Windows.UI;


namespace Foca.Settings;

public static class ColorHelper
{
    public static Color ColorFromHex(string hex)
    {
        hex = hex.TrimStart('#');

        if (hex.Length == 6)
        {
            return Color.FromArgb(
                255,
                Convert.ToByte(hex.Substring(0, 2), 16),
                Convert.ToByte(hex.Substring(2, 2), 16),
                Convert.ToByte(hex.Substring(4, 2), 16));
        }

        if (hex.Length == 8)
        {
            return Color.FromArgb(
                Convert.ToByte(hex.Substring(0, 2), 16),
                Convert.ToByte(hex.Substring(2, 2), 16),
                Convert.ToByte(hex.Substring(4, 2), 16),
                Convert.ToByte(hex.Substring(6, 2), 16));
        }

        throw new FormatException("Color must be #RRGGBB or #AARRGGBB.");
    }
}

public static class JsonOptions
{
    public static readonly JsonSerializerOptions Options = new()
    {
        PropertyNamingPolicy = JsonNamingPolicy.SnakeCaseLower,
        DefaultIgnoreCondition = JsonIgnoreCondition.WhenWritingNull,
        WriteIndented = true,
        Converters =
        {
            new JsonStringEnumConverter(JsonNamingPolicy.SnakeCaseLower)
        }
    };
}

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

    public string DarkModeColor { get; set; } = "#333333";

    public string LightModeColor { get; set; } = "#000000";

    public bool ClickThrough { get; set; } = true;
}

public sealed class Hotkey
{
    public bool Ctrl { get; set; }

    public bool Shift { get; set; }

    public bool Alt { get; set; }

    public bool Win { get; set; }

    public int Key { get; set; }

    public Views.Controls.Hotkey ToControlHotkey()
    {
        var virtualKey = (VirtualKey)Key;
        
        return new Views.Controls.Hotkey(
            virtualKey,
            Ctrl,
            Shift,
            Alt,
            Win);
    }

    public static Hotkey FromControlHotkey(Views.Controls.Hotkey hotkey)
    {
        return new Hotkey
        {
            Key = (int)hotkey.Key,
            Ctrl = hotkey.Ctrl,
            Shift = hotkey.Shift,
            Alt = hotkey.Alt,
            Win = hotkey.Win
        };
    }

    /// <summary>
    /// Builds a patch entry from the picker's HotkeyChanged value.
    /// null (hotkey removed) becomes an explicit "clear".
    /// </summary>
    public static Optional<Hotkey?> ChangeTo(Views.Controls.Hotkey? hotkey)
    {
        return new Optional<Hotkey?>(
            hotkey is null ? null : FromControlHotkey(hotkey));
    }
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
        Key = 81
    };

    [JsonIgnore(Condition = JsonIgnoreCondition.Never)]
    public Hotkey? ToggleOverlay { get; set; } = new()
    {
        Ctrl = true,
        Alt = true,
        Key = 84
    };

    [JsonIgnore(Condition = JsonIgnoreCondition.Never)]
    public Hotkey? ToggleClickThrough { get; set; } = new()
    {
        Ctrl = true,
        Alt = true,
        Key = 75
    };
}

public sealed class SystemSettings
{
    public HotkeySettings Hotkeys { get; set; } = new();

    public string Language { get; set; } = "en-US";

    public Mode Theme { get; set; } = Mode.System;

    public bool LaunchOnStartup { get; set; } = false;

    public bool AutoCheckForUpdates { get; set; } = true;

    public bool AutoUpdate { get; set; } = true;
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
