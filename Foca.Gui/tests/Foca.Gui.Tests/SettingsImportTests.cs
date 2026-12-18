using System.Text.Json;
using Foca.Settings;
using Xunit;

namespace Foca.Gui.Tests;

public class SettingsImportTests
{
    private static string Json(AppSettings settings) => JsonSerializer.Serialize(settings, JsonOptions.Options);

    [Fact]
    public void Accepts_an_exported_file()
    {
        var settings = new AppSettings();
        settings.Overlay.OverlayOpacity = 77;

        Assert.Equal(77, SettingsFile.TryParseImport(Json(settings))?.Overlay.OverlayOpacity);
    }

    [Fact]
    public void Keeps_a_cleared_hotkey_cleared()
    {
        var settings = new AppSettings();
        settings.System.Hotkeys.Quit = null;

        var imported = SettingsFile.TryParseImport(Json(settings));

        Assert.NotNull(imported);
        Assert.Null(imported.System.Hotkeys.Quit);
        Assert.NotNull(imported.System.Hotkeys.ToggleOverlay);
    }

    [Theory]
    [InlineData("")]
    [InlineData("not json")]
    [InlineData("null")]
    [InlineData("[]")]
    [InlineData("{\"name\":\"some other file\"}")]
    [InlineData("{\"overlay\":null,\"system\":{}}")]
    [InlineData("{\"overlay\":{},\"system\":{\"hotkeys\":null}}")]
    [InlineData("{\"overlay\":{\"dark_mode_color\":\"zzz\"},\"system\":{}}")]
    public void Rejects_anything_else(string json) => Assert.Null(SettingsFile.TryParseImport(json));

    [Fact]
    public void Rejects_a_truncated_file()
    {
        string json = Json(new AppSettings());
        Assert.Null(SettingsFile.TryParseImport(json[..(json.Length / 2)]));
    }
}
