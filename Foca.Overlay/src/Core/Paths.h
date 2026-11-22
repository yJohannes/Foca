#pragma once

#include <filesystem>
#include <string_view>


namespace Foca::Core::Paths
{
	namespace fs = std::filesystem;

	fs::path GetExecutableDirectory();
	fs::path GetLocalAppDataPath();
	fs::path GetLogDirectory();
	fs::path GetLogFile();
	fs::path GetSettingsDirectory();
	fs::path GetSettingsFile();

	inline fs::path GetResourcePath(std::string_view relative_path)
	{
		return GetExecutableDirectory() / relative_path;
	}

	inline const fs::path Assets = GetExecutableDirectory() / "assets";
    inline const fs::path Fonts = Assets / "fonts";
    inline const fs::path FontInter = Fonts / "Inter.ttf";

	void OpenInExplorer(const fs::path& path);
}
