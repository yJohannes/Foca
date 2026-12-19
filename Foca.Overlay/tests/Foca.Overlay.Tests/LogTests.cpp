#include "pch.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include <gtest/gtest.h>

#include "Core/Log.h"
#include "Windowing/Model/WindowInfo.h"

using Foca::Core::Log;


// Titles can be private, for example the subject of an email.
TEST(Log, OnlyDebugBuildsWriteWindowTitles)
{
    const auto file = std::filesystem::temp_directory_path()
        / ("Foca.Overlay.Tests." + std::to_string(::GetCurrentProcessId()) + ".log");

    Log::Initialize(file);
    FOCA_LOG_INFO("started");
    Foca::Windowing::LogWindowInfo({ .title = L"My sécret ä 日本" });

    // Skipped messages must not cost anything, such as looking up a title.
    bool evaluated = false;
    FOCA_LOG_DEBUG("{}", evaluated = true);

    Log::Shutdown();
    Log::GetCoreLogger().reset(); // Closes the file, and the other tests don't log.

    std::ifstream stream(file);
    const std::string text(std::istreambuf_iterator<char>(stream), {});
    stream.close();
    std::filesystem::remove(file);

#ifdef _DEBUG
    const bool expected = true;
#else
    const bool expected = false;
#endif

    EXPECT_TRUE(text.find("started") != std::string::npos) << text;
    EXPECT_EQ(text.find("My sécret ä 日本") != std::string::npos, expected) << text;
    EXPECT_EQ(evaluated, expected);
}
