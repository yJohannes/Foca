#include "pch.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>

#include <gtest/gtest.h>

#include "Core/CrashDumps.h"

namespace fs = std::filesystem;
namespace CrashDumps = Foca::Core::CrashDumps;


class CrashDumpTest : public testing::Test
{
protected:
    void SetUp() override { fs::create_directories(directory_); }
    void TearDown() override { fs::remove_all(directory_); }

    const fs::path directory_ = fs::temp_directory_path()
        / ("Foca.Overlay.Tests.Dumps." + std::to_string(::GetCurrentProcessId()));
};

TEST_F(CrashDumpTest, WritesAMinidump)
{
    const fs::path file = directory_ / "test.dmp";

    ASSERT_TRUE(CrashDumps::Write(file, nullptr, ::GetCurrentThreadId()));

    char signature[4]{};
    std::ifstream(file, std::ios::binary).read(signature, 4);
    EXPECT_EQ(std::string(signature, 4), "MDMP");
}

TEST_F(CrashDumpTest, KeepsOnlyTheNewestDumps)
{
    const auto now = fs::file_time_type::clock::now();

    for (int i = 0; i < 7; ++i)
    {
        const fs::path file = directory_ / (std::to_string(i) + ".dmp");
        std::ofstream(file) << i;
        fs::last_write_time(file, now - std::chrono::hours(i)); // 0 is the newest
    }

    std::ofstream(directory_ / "notes.txt") << "not a dump";

    CrashDumps::RemoveOldest(directory_, 4);

    for (int i = 0; i < 7; ++i)
        EXPECT_EQ(fs::exists(directory_ / (std::to_string(i) + ".dmp")), i < 4) << i;

    EXPECT_TRUE(fs::exists(directory_ / "notes.txt"));
}
