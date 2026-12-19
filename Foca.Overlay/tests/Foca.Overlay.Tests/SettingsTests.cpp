#include "pch.h"

#include <filesystem>
#include <fstream>

#include <gtest/gtest.h>

#include "Settings/AppSettings.h"
#include "Settings/SettingsManager.h"
#include "Settings/SettingsSync.h"

using namespace Foca::Settings;

namespace
{
    AppSettings Patched(const char* patch, AppSettings settings = {})
    {
        SettingsSync::Apply(settings, SettingsSync::Parse(patch));
        return settings;
    }
}


TEST(Settings, InvalidColorBecomesTheDefaultAndTheRestIsKept)
{
    const auto settings = json::parse(R"({"overlay": {
        "dark_mode_color": "#80112233", "light_mode_color": "#ABCDEF", "overlay_opacity": 42}})")
        .get<AppSettings>();

    EXPECT_EQ(settings.overlay.dark_mode_color, OverlaySettings{}.dark_mode_color);
    EXPECT_EQ(settings.overlay.light_mode_color, "#ABCDEF");
    EXPECT_EQ(settings.overlay.overlay_opacity, 42);
}

TEST(Settings, NullHotkeyMeansNoneAndMissingMeansDefault)
{
    const auto settings = json::parse(R"({"system": {"hotkeys": {"quit": null}}})").get<AppSettings>();

    EXPECT_FALSE(settings.system.hotkeys.quit);
    ASSERT_TRUE(settings.system.hotkeys.toggle_overlay);
    EXPECT_EQ(settings.system.hotkeys.toggle_overlay->key, 'T');
}

TEST(Settings, SurviveARoundTripThroughJson)
{
    AppSettings settings;
    settings.overlay.backdrop_material = Foca::Backdrop::Material::DwmBlur;
    settings.overlay.theme = Foca::Theme::Mode::Dark;
    settings.overlay.dark_mode_color = "#010203";
    settings.overlay.click_through = false;
    settings.system.hotkeys.quit = std::nullopt;
    settings.window.x = -20;

    const json saved = settings;

    EXPECT_EQ(json(saved.get<AppSettings>()), saved);
}

TEST(SettingsManager, SavesAndLoadsAFile)
{
    const auto directory = std::filesystem::temp_directory_path()
        / ("Foca.Overlay.Tests." + std::to_string(::GetCurrentProcessId()));
    const auto path = directory / "settings.json";

    EXPECT_EQ(json(SettingsManager::Load(path)), json(AppSettings{})) << "A missing file means defaults.";

    AppSettings settings;
    settings.overlay.overlay_opacity = 12;
    SettingsManager::Save(path, settings);

    EXPECT_EQ(SettingsManager::Load(path).overlay.overlay_opacity, 12);

    std::filesystem::remove_all(directory);
}


TEST(SettingsPatch, ChangesOnlyWhatItContains)
{
    json expected = AppSettings{};
    expected["overlay"]["overlay_opacity"] = 7;

    EXPECT_EQ(json(Patched(R"({"overlay": {"overlay_opacity": 7}})")), expected);
}

TEST(SettingsPatch, SkipsAnInvalidColorButAppliesTheRest)
{
    AppSettings settings;
    settings.overlay.light_mode_color = "#ABCDEF";

    const auto patched = Patched(R"({"overlay": {
        "light_mode_color": "#80112233", "dark_mode_color": "#010203", "overlay_opacity": 7}})", settings);

    EXPECT_EQ(patched.overlay.light_mode_color, "#ABCDEF");
    EXPECT_EQ(patched.overlay.dark_mode_color, "#010203");
    EXPECT_EQ(patched.overlay.overlay_opacity, 7);
}

TEST(SettingsPatch, HotkeyCanBeReplacedClearedOrLeftAlone)
{
    const auto patched = Patched(R"({"system": {"hotkeys": {"quit": null}}})");
    EXPECT_FALSE(patched.system.hotkeys.quit);
    EXPECT_TRUE(patched.system.hotkeys.toggle_overlay);

    const auto replaced = Patched(R"({"system": {"hotkeys": {"quit": {"alt": true, "key": 88}}}})", patched);
    ASSERT_TRUE(replaced.system.hotkeys.quit);
    EXPECT_TRUE(replaced.system.hotkeys.quit->alt);
    EXPECT_FALSE(replaced.system.hotkeys.quit->ctrl);
    EXPECT_EQ(replaced.system.hotkeys.quit->key, 88);
}

TEST(SettingsPatch, InvalidJsonChangesNothing)
{
    EXPECT_EQ(json(Patched("{not json")), json(AppSettings{}));
}
