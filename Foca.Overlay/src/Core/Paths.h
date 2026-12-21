#pragma once

#include <filesystem>


namespace Foca::Core::Paths
{
	namespace fs = std::filesystem;

	fs::path GetLocalAppDataPath();
	fs::path GetLogDirectory();
	fs::path GetLogFile();
	fs::path GetCrashDumpDirectory();
	fs::path GetSettingsDirectory();
	fs::path GetSettingsFile();

	void OpenInExplorer(const fs::path& path);
}
