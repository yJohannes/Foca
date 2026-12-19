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
        var settings = new AppSettings();

        SettingsSync.Apply(settings, new SettingsPatch { Overlay = new OverlaySettingsPatch { OverlayOpacity = 5 } });

        Assert.Equal(5, settings.Overlay.OverlayOpacity);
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
        var settings = new AppSettings();

        SettingsSync.Apply(settings, new SettingsPatch
        {
            System = new SystemSettingsPatch { Hotkeys = new HotkeySettingsPatch { Quit = new Optional<Hotkey?>(null) } }
        });

        Assert.Null(settings.System.Hotkeys.Quit);
        Assert.NotNull(settings.System.Hotkeys.ToggleOverlay);
    }
}
