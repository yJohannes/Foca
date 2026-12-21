using System.Text.Json;
using Foca.Settings;
using Xunit;

namespace Foca.Gui.Tests;

public class SettingsPatchTests
{
    private static string Json(HotkeySettingsPatch hotkeys) => JsonSerializer.Serialize(
        new SettingsPatch { System = new SystemSettingsPatch { Hotkeys = hotkeys } }, JsonOptions.Options);

    [Fact]
    public void Only_changes_what_is_in_the_patch()
    {
        var original = new AppSettings();

        var settings = SettingsSync.Apply(original, new SettingsPatch { Overlay = new OverlaySettingsPatch { OverlayOpacity = 5 } });

        Assert.Equal(5, settings.Overlay.OverlayOpacity);
        Assert.Equal(new OverlaySettings().OverlayOpacity, original.Overlay.OverlayOpacity);
        Assert.Equal(new OverlaySettings().AcrylicOpacity, settings.Overlay.AcrylicOpacity);
        Assert.NotNull(settings.System.Hotkeys.Quit);
    }

    // The overlay relies on this difference: missing = unchanged, null = remove the hotkey.
    [Fact]
    public void Cleared_hotkey_is_null_and_unchanged_hotkey_is_missing()
    {
        using var json = JsonDocument.Parse(Json(new HotkeySettingsPatch { Quit = new Optional<Hotkey?>(null) }));
        var hotkeys = json.RootElement.GetProperty("system").GetProperty("hotkeys");

        Assert.Equal(JsonValueKind.Null, hotkeys.GetProperty("quit").ValueKind);
        Assert.False(hotkeys.TryGetProperty("toggle_overlay", out _));
    }

    [Fact]
    public void Clearing_a_hotkey_leaves_the_others()
    {
        var settings = SettingsSync.Apply(new AppSettings(), new SettingsPatch
        {
            System = new SystemSettingsPatch { Hotkeys = new HotkeySettingsPatch { Quit = new Optional<Hotkey?>(null) } }
        });

        Assert.Null(settings.System.Hotkeys.Quit);
        Assert.NotNull(settings.System.Hotkeys.ToggleOverlay);
    }

    // A merge could otherwise keep a modifier of the old hotkey.
    [Fact]
    public void A_new_hotkey_replaces_the_old_one_as_a_whole()
    {
        var ctrlX = new Hotkey { Ctrl = true, Key = Windows.System.VirtualKey.X };

        var settings = SettingsSync.Apply(new AppSettings(), new SettingsPatch
        {
            System = new SystemSettingsPatch { Hotkeys = new HotkeySettingsPatch { Quit = new Optional<Hotkey?>(ctrlX) } }
        });

        Assert.Equal(ctrlX, settings.System.Hotkeys.Quit);
    }

    [Fact]
    public void A_list_is_replaced_as_a_whole()
    {
        var original = new AppSettings { Overlay = new OverlaySettings { UndimmedScreens = ["a", "b"] } };

        var settings = SettingsSync.Apply(original, new SettingsPatch { Overlay = new OverlaySettingsPatch { UndimmedScreens = ["c"] } });

        Assert.Equal(["c"], settings.Overlay.UndimmedScreens);
    }
}
