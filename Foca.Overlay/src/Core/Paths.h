#pragma once

#include <Windows.h>
#include <filesystem>
#include <shlobj.h>

namespace Foca::Core::Paths
{
	std::filesystem::path GetExecutableDirectory();
	std::filesystem::path GetLocalAppDataPath();
	std::filesystem::path GetLogDirectory();
	std::filesystem::path GetLogFile();
	std::filesystem::path GetSettingsDirectory();
	std::filesystem::path GetSettingsFile();
}