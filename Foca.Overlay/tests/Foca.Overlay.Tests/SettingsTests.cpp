#include "pch.h"

#include <filesystem>
#include <fstream>
#include <thread>

#include <gtest/gtest.h>

#include "Settings/AppSettings.h"
#include "Settings/SettingsManager.h"

using namespace Foca::Settings;

namespace
{
    AppSettings Patched(const char* patch, AppSettings settings = {})
    {
        ApplyPatch(settings, json::parse(patch));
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

    EXPECT_EQ(json(settings).get<AppSettings>(), settings);
}

TEST(Settings, MissingValuesAreTheDefaults)
{
    const json defaults = AppSettings{};

    EXPECT_EQ(json(json::parse("{}").get<AppSettings>()), defaults);
    EXPECT_EQ(json(json::parse(R"({"overlay": {}, "system": {"hotkeys": {}}})").get<AppSettings>()), defaults);
}

TEST(Settings, OpacityIsLimited)
{
    const auto settings = json::parse(R"({"overlay": {"acrylic_opacity": -5, "overlay_opacity": 130}})").get<AppSettings>();

    EXPECT_EQ(settings.overlay.acrylic_opacity, 0);
    EXPECT_EQ(settings.overlay.overlay_opacity, 100);
}


// Each of these is wrong on its own. Everything else has to keep working.
class InvalidSetting : public testing::TestWithParam<const char*> {};

TEST_P(InvalidSetting, InTheFileBecomesTheDefault)
{
    const json defaults = AppSettings{};

    EXPECT_EQ(json(json::parse(GetParam()).get<AppSettings>()), defaults);
}

TEST_P(InvalidSetting, InAPatchIsSkippedButTheRestIsApplied)
{
    // Not the defaults, so a reset to the default would be noticed too.
    AppSettings settings;
    settings.overlay = { Foca::Backdrop::Material::DwmBlur, 11, 12, Foca::Theme::Mode::Dark, "#010203", "#040506", false, false, { "a" } };
    settings.system.hotkeys.quit = Hotkey{ .win = true, .key = 'X' };

    // A valid change in the other section, which has to be applied.
    json patch = json::parse(GetParam());
    json expected = settings;

    if (patch.contains("overlay"))
    {
        patch["system"]["hotkeys"]["toggle_overlay"] = nullptr;
        expected["system"]["hotkeys"]["toggle_overlay"] = nullptr;
    }
    else
    {
        patch["overlay"]["fade"] = true;
        expected["overlay"]["fade"] = true;
    }

    EXPECT_EQ(json(Patched(patch.dump().c_str(), settings)), expected);
}

INSTANTIATE_TEST_SUITE_P(Settings, InvalidSetting, testing::Values(
    R"({"overlay": 5})",
    R"({"overlay": null})",
    R"({"overlay": {"backdrop_material": "glass"}})",
    R"({"overlay": {"backdrop_material": 1}})",
    R"({"overlay": {"theme": null}})",
    R"({"overlay": {"overlay_opacity": "50"}})",
    R"({"overlay": {"overlay_opacity": 5000000000}})",
    R"({"overlay": {"overlay_opacity": 18446744073709551615}})",
    R"({"overlay": {"dark_mode_color": 0}})",
    R"({"overlay": {"light_mode_color": "#80112233"}})",
    R"({"overlay": {"click_through": "yes"}})",
    R"({"overlay": {"undimmed_screens": "b"}})",
    R"({"overlay": {"undimmed_screens": ["b", 1]}})",
    R"({"system": {"hotkeys": []}})",
    R"({"system": {"language": 5}})",
    R"({"system": {"hotkeys": {"quit": "Ctrl+Q"}}})",
    R"({"system": {"hotkeys": {"quit": {"ctrl": true}}}})",
    R"({"system": {"hotkeys": {"quit": {"ctrl": true, "key": "Q"}}}})",
    R"({"system": {"hotkeys": {"quit": {"ctrl": "true", "key": 81}}}})"));


class SettingsManagerTest : public testing::Test
{
protected:
    void SetUp() override { std::filesystem::create_directories(directory_); }
    void TearDown() override { std::filesystem::remove_all(directory_); }

    void Write(const char* text) const { std::ofstream(path_) << text; }

    /// Opens the file without sharing it, as another program could.
    HANDLE Lock() const
    {
        return ::CreateFileW(path_.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    }

    const std::filesystem::path directory_ = std::filesystem::temp_directory_path()
        / ("Foca.Overlay.Tests." + std::to_string(::GetCurrentProcessId()));
    const std::filesystem::path path_ = directory_ / "settings.json";
};

TEST_F(SettingsManagerTest, MissingFileMeansDefaults)
{
    EXPECT_EQ(json(SettingsManager::Load(path_)), json(AppSettings{}));
}

TEST_F(SettingsManagerTest, LoadsAFile)
{
    Write(R"({"version": "1.0.0", "overlay": {"overlay_opacity": 12}, "window": {"x": 5}})");

    AppSettings expected;
    expected.overlay.overlay_opacity = 12;

    EXPECT_EQ(json(SettingsManager::Load(path_)), json(expected));
}

TEST_F(SettingsManagerTest, WaitsForAFileThatIsInUse)
{
    Write(R"({"overlay": {"overlay_opacity": 12}})");
    const HANDLE lock = Lock();
    ASSERT_NE(lock, INVALID_HANDLE_VALUE);

    std::thread other_program([lock] { ::Sleep(120); ::CloseHandle(lock); });

    int opacity = 0;
    EXPECT_NO_THROW(opacity = SettingsManager::Load(path_).overlay.overlay_opacity);
    other_program.join();

    EXPECT_EQ(opacity, 12);
}

TEST_F(SettingsManagerTest, GivesUpOnAFileThatStaysInUse)
{
    Write("{}");
    const HANDLE lock = Lock();
    ASSERT_NE(lock, INVALID_HANDLE_VALUE);

    EXPECT_THROW(SettingsManager::Load(path_), std::system_error);

    ::CloseHandle(lock);
}

TEST_F(SettingsManagerTest, RejectsAFileThatIsNotSettings)
{
    Write("{\"overlay\": {");
    EXPECT_THROW(SettingsManager::Load(path_), std::exception);

    Write("[]");
    EXPECT_THROW(SettingsManager::Load(path_), std::exception);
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

TEST(SettingsPatch, OpacityIsLimited)
{
    EXPECT_EQ(Patched(R"({"overlay": {"overlay_opacity": 130}})").overlay.overlay_opacity, 100);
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

TEST(SettingsPatch, OneThatIsNotAnObjectChangesNothing)
{
    EXPECT_EQ(json(Patched("[]")), json(AppSettings{}));
    EXPECT_EQ(json(Patched("null")), json(AppSettings{}));
}

TEST(SettingsPatch, SettingsOnlyTheGuiUsesAreIgnored)
{
    EXPECT_EQ(json(Patched(R"({"system": {"launch_on_startup": true}, "window": {"x": 5}})")), json(AppSettings{}));
}
