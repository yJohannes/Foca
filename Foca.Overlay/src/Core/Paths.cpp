#include "pch.h" 
// #include <shellapi.h>
// #include <string>
#include "Paths.h"

#include <shlobj.h>


namespace Foca::Core::Paths
{
	std::filesystem::path GetLocalAppDataPath()
	{
		PWSTR path = nullptr;

		const HRESULT hr = ::SHGetKnownFolderPath(
			FOLDERID_LocalAppData,
			KF_FLAG_DEFAULT,
			nullptr,
			&path);

		if (FAILED(hr))
		{
			throw std::runtime_error("Failed to get LocalAppData path.");
		}

		std::filesystem::path result(path);

		::CoTaskMemFree(path);

		return result;
	}

	std::filesystem::path GetLogDirectory()
	{
		return GetLocalAppDataPath() / "Foca" / "Logs";
	}

	std::filesystem::path GetLogFile()
	{
		return GetLogDirectory() / "Foca.Overlay.log";
	}

	std::filesystem::path GetCrashDumpDirectory()
	{
		return GetLocalAppDataPath() / "Foca" / "CrashDumps";
	}


	std::filesystem::path GetSettingsDirectory()
	{
		return GetLocalAppDataPath() / "Foca" / "Settings";
	}

	std::filesystem::path GetSettingsFile()
	{
		return GetSettingsDirectory() / "settings.json";
	}

	void OpenInExplorer(const std::filesystem::path& path)
	{
		std::wstring args = L"/select,\"" + path.wstring() + L"\"";

		::ShellExecuteW(
			nullptr,
			L"open",
			L"explorer.exe",
			args.c_str(),
			nullptr,
			SW_SHOWNORMAL
		);
	}
}