using System;
using System.Text.Json;
using Foca.Helpers;
using Foca.Settings;
using Windows.System;
using Windows.UI;
using Xunit;

namespace Foca.Gui.Tests;

/// <summary>The settings file is shared with the overlay and with older versions, so its format must not change.</summary>
public class SettingsFormatTests
{
    private const string HotkeyJson = """{"ctrl":true,"shift":false,"alt":true,"win":false,"key":81}""";

    private static readonly Hotkey CtrlAltQ = new() { Ctrl = true, Alt = true, Key = VirtualKey.Q };

    [Fact]
    public void Hotkey_is_written_with_a_numeric_key()
    {
        var options = new JsonSerializerOptions(JsonOptions.Options) { WriteIndented = false };

        Assert.Equal(HotkeyJson, JsonSerializer.Serialize(CtrlAltQ, options));
    }

    [Fact]
    public void Existing_settings_file_still_loads()
    {
        var settings = SettingsFile.LoadFromJson($$"""
            {
              "version": "1.0.0",
              "overlay": { "backdrop_material": "dwm_blur", "overlay_opacity": 42, "theme": "dark", "dark_mode_color": "#112233" },
              "system": { "hotkeys": { "quit": {{HotkeyJson}}, "toggle_overlay": null }, "language": "fi-FI" },
              "window": { "x": 10, "y": 20, "width": 800, "height": 600 }
            }
            """);

        Assert.Equal(BackdropMaterial.DwmBlur, settings.Overlay.BackdropMaterial);
        Assert.Equal(42, settings.Overlay.OverlayOpacity);
        Assert.Equal(Mode.Dark, settings.Overlay.Theme);
        Assert.Equal(CtrlAltQ, settings.System.Hotkeys.Quit);
        Assert.Null(settings.System.Hotkeys.ToggleOverlay);
        Assert.Equal("fi-FI", settings.System.Language);
        Assert.Equal(800, settings.Window.Width);
    }

    [Fact]
    public void A_null_list_of_screens_is_empty()
    {
        var settings = SettingsFile.LoadFromJson("""{ "overlay": { "undimmed_screens": null } }""");

        Assert.Empty(settings.Overlay.UndimmedScreens);
    }

    [Fact]
    public void Hotkey_has_a_readable_name()
    {
        Assert.Equal("Ctrl + Alt + Q", CtrlAltQ.ToString());
        Assert.Equal("Shift + Win + 1", new Hotkey { Shift = true, Win = true, Key = VirtualKey.Number1 }.ToString());
    }

    [Fact]
    public void Colors_convert_both_ways()
    {
        Assert.Equal(Color.FromArgb(255, 0x12, 0xAB, 0xFF), HexColor.Parse("#12abff"));
        Assert.Equal(Color.FromArgb(0x80, 1, 2, 3), HexColor.Parse("#80010203"));
        Assert.Equal("#12ABFF", HexColor.Format(Color.FromArgb(255, 0x12, 0xAB, 0xFF)));
        Assert.Throws<FormatException>(() => HexColor.Parse("#123"));
    }
}
