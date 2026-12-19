#include "pch.h"

#include <filesystem>
#include <fstream>
#include <string>

#include <gtest/gtest.h>

#include "Core/Audio.h"
#include "Core/Log.h"
#include "Core/Strings.h"
#include "Settings/SettingsManager.h"

namespace fs = std::filesystem;
using Foca::Core::Log;


/// The user's name is part of most paths and can have any characters. No single code page
/// has all of these, so converting the path to one fails.
class PathTest : public testing::Test
{
protected:
    void SetUp() override { fs::create_directories(directory_); }
    void TearDown() override { fs::remove_all(directory_); }

    const std::wstring name_ = L"Äö Иван 日本";
    const fs::path directory_ = fs::temp_directory_path()
        / (L"Foca.Overlay.Tests." + std::to_wstring(::GetCurrentProcessId()) + L" " + name_);
};

TEST_F(PathTest, LogFile)
{
    const fs::path file = directory_ / "Logs" / "test.log";

    Log::Initialize(file);
    FOCA_LOG_INFO("started");
    Log::Shutdown();
    Log::GetCoreLogger().reset(); // Closes the file, and the other tests don't log.

    EXPECT_TRUE(fs::exists(file));
    EXPECT_GT(fs::file_size(file), 0u);
}

TEST_F(PathTest, Sound)
{
    const fs::path sound = directory_ / "select.mp3";
    fs::copy_file(fs::path(__FILE__).parent_path() / "../../assets/sounds/zen/select.mp3", sound);

    Foca::Audio audio;
    if (!audio.Initialize())
        GTEST_SKIP() << "There is no audio device.";

    EXPECT_TRUE(audio.LoadSound("select", sound));
}

TEST_F(PathTest, Settings)
{
    using Foca::Settings::SettingsManager;
    const fs::path file = directory_ / "settings.json";

    SettingsManager::Save(file, {});
    EXPECT_NO_THROW(SettingsManager::Load(file));

    std::ofstream(file) << "[]";

    try
    {
        SettingsManager::Load(file);
        FAIL() << "It isn't a settings file.";
    }
    catch (const std::exception& e)
    {
        // The message is in the log, so it must name the file.
        EXPECT_NE(std::string(e.what()).find(Foca::Core::Strings::WideToUtf8(name_)), std::string::npos) << e.what();
    }
}
