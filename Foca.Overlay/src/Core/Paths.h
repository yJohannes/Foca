#pragma once

#include <filesystem>


namespace Foca::Core::Paths
{
	std::filesystem::path GetExecutableDirectory();
	std::filesystem::path GetLocalAppDataPath();
	std::filesystem::path GetLogDirectory();
	std::filesystem::path GetLogFile();
	std::filesystem::path GetSettingsDirectory();
	std::filesystem::path GetSettingsFile();

	void OpenInExplorer(const std::filesystem::path& path);
}