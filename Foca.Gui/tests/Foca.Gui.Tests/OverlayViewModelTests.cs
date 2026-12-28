using System;
using System.Collections.Generic;
using System.Linq;
using System.Text.Json;
using System.Threading.Tasks;
using Foca.Helpers;
using Foca.Interop;
using Foca.Models;
using Foca.Services;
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
        ClickThrough = false,
        Fade = false,
        UndimmedScreens = ["tv", "not connected"]
    };

    private static readonly Screen Laptop = new("laptop", Name: null, IsBuiltIn: true, IsMain: true, 1920, 1080);
    private static readonly Screen Tv = new("tv", "Some TV", IsBuiltIn: false, IsMain: false, 3840, 2160);

    private OverlayViewModel CreateViewModel() => new(_test.Service, new KeysAsTexts());

    [Fact]
    public void Acrylic_opacity_can_only_be_changed_for_acrylic()
    {
        var viewModel = CreateViewModel();
        var changed = new List<string?>();
        viewModel.PropertyChanged += (_, e) => changed.Add(e.PropertyName);
        Assert.False(viewModel.IsAcrylic);

        viewModel.BackdropMaterial = BackdropMaterial.Acrylic;

        Assert.True(viewModel.IsAcrylic);
        Assert.Contains(nameof(viewModel.IsAcrylic), changed);
    }

    [Fact]
    public void Shows_the_settings_without_writing_them()
    {
        var viewModel = CreateViewModel();

        Assert.Equal(42, viewModel.OverlayOpacity);
        Assert.Equal(17, viewModel.AcrylicOpacity);
        Assert.Equal(BackdropMaterial.DwmBlur, viewModel.BackdropMaterial);
        Assert.Equal(Mode.Dark, viewModel.Theme);
        Assert.Equal(HexColor.Parse("#112233"), viewModel.LightModeColor);
        Assert.Equal(HexColor.Parse("#445566"), viewModel.DarkModeColor);
        Assert.False(viewModel.ClickThrough);
        Assert.False(viewModel.Fade);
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
        { v => v.ClickThrough = true, """{"click_through":true}""" },
        { v => v.Fade = true, """{"fade":true}""" }
    };

    [Theory]
    [MemberData(nameof(Changes))]
    public void A_change_writes_only_that_setting(Action<OverlayViewModel> change, string expected)
    {
        var viewModel = CreateViewModel();

        change(viewModel);
        change(viewModel); // the same value again is not a change

        Assert.Equal(expected, Assert.Single(_changes));
    }

    [Fact]
    public void Shows_which_screens_are_dimmed()
    {
        var viewModel = CreateViewModel();
        viewModel.SetScreens([Laptop, Tv]);

        Assert.Equal(
            [("/OverlayPage/BuiltInScreen", "1920 \u00D7 1080, /OverlayPage/MainScreen", true), ("Some TV", "3840 \u00D7 2160", false)],
            viewModel.Screens.Select(s => (s.Name, s.Details, s.IsDimmed)));
        Assert.Empty(_changes);
    }

    [Fact]
    public void Choosing_a_screen_keeps_the_choice_for_the_others()
    {
        var viewModel = CreateViewModel();
        viewModel.SetScreens([Laptop, Tv]);

        viewModel.Screens[0].IsDimmed = false;
        viewModel.Screens[1].IsDimmed = true;

        Assert.Equal(
            [
                """{"undimmed_screens":["tv","not connected","laptop"]}""",
                """{"undimmed_screens":["not connected","laptop"]}"""
            ],
            _changes);
    }

    [Fact]
    public void The_list_follows_the_connected_screens()
    {
        var viewModel = CreateViewModel();
        viewModel.SetScreens([Laptop, Tv]);
        viewModel.Screens[0].IsDimmed = false;
        var shown = viewModel.Screens.ToList();

        viewModel.SetScreens([Laptop with { }, Tv with { }]);
        Assert.Equal(shown, viewModel.Screens);

        viewModel.SetScreens([Laptop with { Width = 1280 }]);
        Assert.False(Assert.Single(viewModel.Screens).IsDimmed);
    }

    [Fact]
    public async Task Finds_the_connected_screens()
    {
        var screens = await Screens.GetAsync();

        Assert.Equal(screens.Count, screens.Select(s => s.Id).Distinct().Count());
        Assert.All(screens, s => Assert.True(s.Id != "" && s.Width > 0 && s.Height > 0));
    }

    private sealed class KeysAsTexts : ILocalizationService
    {
        public string GetLocalizedString(string key) => key;
        public Task SetLanguageAsync(string language) => Task.CompletedTask;
    }
}
