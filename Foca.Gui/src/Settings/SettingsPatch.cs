using System.Collections.Generic;
using System.Text.Json;

namespace Foca.Settings;

// Each class has the properties of its part of AppSettings, nullable: null means unchanged.
// The names and the JSON must match, because a patch is applied by merging its JSON.

public sealed class OverlaySettingsPatch
{
    public BackdropMaterial? BackdropMaterial { get; set; }

    public int? AcrylicOpacity { get; set; }
    public int? OverlayOpacity { get; set; }

    public Mode? Theme { get; set; }

    public string? DarkModeColor { get; set; }
    public string? LightModeColor { get; set; }

    public bool? ClickThrough { get; set; }

    public bool? Fade { get; set; }

    /// <summary>Replaces the whole list.</summary>
    public List<string>? UndimmedScreens { get; set; }
}

public sealed class HotkeySettingsPatch
{
    // null            = leave unchanged
    // Optional(null)  = remove the hotkey
    // Optional(hk)    = replace the hotkey
    public Optional<Hotkey?>? Quit { get; set; }
    public Optional<Hotkey?>? ToggleOverlay { get; set; }
    public Optional<Hotkey?>? ToggleLayer { get; set; }
    public Optional<Hotkey?>? ToggleClickThrough { get; set; }

    public static HotkeySettingsPatch Everything(HotkeySettings hotkeys) => new()
    {
        Quit = new Optional<Hotkey?>(hotkeys.Quit),
        ToggleOverlay = new Optional<Hotkey?>(hotkeys.ToggleOverlay),
        ToggleLayer = new Optional<Hotkey?>(hotkeys.ToggleLayer),
        ToggleClickThrough = new Optional<Hotkey?>(hotkeys.ToggleClickThrough)
    };
}

public sealed class SystemSettingsPatch
{
    public HotkeySettingsPatch? Hotkeys { get; set; }

    public string? Language { get; set; }
    public Mode? Theme { get; set; }

    public bool? LaunchOnStartup { get; set; }

    public bool? ShowGettingStarted { get; set; }

    public bool? StartDimmingOnOpen { get; set; }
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

    /// <summary>A patch with every setting the overlay uses.</summary>
    public static SettingsPatch Everything(AppSettings settings) => new()
    {
        Overlay = JsonSerializer.SerializeToNode(settings.Overlay, JsonOptions.Options)
            .Deserialize<OverlaySettingsPatch>(JsonOptions.Options),
        System = new SystemSettingsPatch
        {
            Hotkeys = HotkeySettingsPatch.Everything(settings.System.Hotkeys),
            Language = settings.System.Language
        }
    };
}
