using System;
using System.Collections.Generic;
using System.Text.Json;
using System.Threading.Tasks;
using Foca.Helpers;
using Foca.Settings;
using Foca.ViewModels;
using Xunit;

namespace Foca.Gui.Tests;

public sealed class OverlayViewModelTests : IAsyncLifetime
{
    private static readonly JsonSerializerOptions Compact = new(JsonOptions.Options) { WriteIndented = false };

    private readonly List<string> _changes = [];
    private readonly TestSettings _test = new(new AppSettings { Overlay = Settings });

    public OverlayViewModelTests()
        => _test.Service.Changed += patch => _changes.Add(JsonSerializer.Serialize(patch.Overlay, Compact));

    public Task InitializeAsync() => Task.CompletedTask;

    public async Task DisposeAsync() => await _test.DisposeAsync();

    private static OverlaySettings Settings => new()
    {
        OverlayOpacity = 42,
        AcrylicOpacity = 17,
        BackdropMaterial = BackdropMaterial.DwmBlur,
        Theme = Mode.Dark,
        LightModeColor = "#112233",
        DarkModeColor = "#445566",
        ClickThrough = false
    };

    [Fact]
    public void Shows_the_settings_without_writing_them()
    {
        var viewModel = new OverlayViewModel(_test.Service);

        Assert.Equal(42, viewModel.OverlayOpacity);
        Assert.Equal(17, viewModel.AcrylicOpacity);
        Assert.Equal(BackdropMaterial.DwmBlur, viewModel.BackdropMaterial);
        Assert.Equal(Mode.Dark, viewModel.Theme);
        Assert.Equal(HexColor.Parse("#112233"), viewModel.LightModeColor);
        Assert.Equal(HexColor.Parse("#445566"), viewModel.DarkModeColor);
        Assert.False(viewModel.ClickThrough);
        Assert.Empty(_changes);
    }

    public static TheoryData<Action<OverlayViewModel>, string> Changes => new()
    {
        { v => v.OverlayOpacity = 60, """{"overlay_opacity":60}""" },
        { v => v.AcrylicOpacity = 61, """{"acrylic_opacity":61}""" },
        { v => v.BackdropMaterial = BackdropMaterial.Acrylic, """{"backdrop_material":"acrylic"}""" },
        { v => v.Theme = Mode.Light, """{"theme":"light"}""" },
        { v => v.LightModeColor = HexColor.Parse("#ABCDEF"), """{"light_mode_color":"#ABCDEF"}""" },
        { v => v.DarkModeColor = HexColor.Parse("#FEDCBA"), """{"dark_mode_color":"#FEDCBA"}""" },
        { v => v.ClickThrough = true, """{"click_through":true}""" }
    };

    [Theory]
    [MemberData(nameof(Changes))]
    public void A_change_writes_only_that_setting(Action<OverlayViewModel> change, string expected)
    {
        var viewModel = new OverlayViewModel(_test.Service);

        change(viewModel);
        change(viewModel); // the same value again is not a change

        Assert.Equal(expected, Assert.Single(_changes));
    }
}
