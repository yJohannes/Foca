#include "pch.h"
#include "SettingsManager.h"

#include <fstream>
#include <iomanip>

#include "Core/Strings.h"


namespace Foca::Settings
{
    namespace
    {
        // The GUI, antivirus or search indexing can have the file open for a moment.
        std::ifstream OpenWithRetry(const std::filesystem::path& path)
        {
            constexpr int max_attempts = 10;

            for (int attempt = 1; ; ++attempt)
            {
                std::ifstream file(path);

                if (file)
                    return file;

                if (attempt == max_attempts)
                {
                    throw std::system_error(
                        static_cast<int>(::GetLastError()),
                        std::system_category(),
                        "Failed to open settings file: " + Core::Strings::WideToUtf8(path.wstring()));
                }

                ::Sleep(50);
            }
        }
    }

    AppSettings SettingsManager::Load(const std::filesystem::path& path)
    {
        if (!std::filesystem::exists(path))
            return {};

        std::ifstream file = OpenWithRetry(path);

        nlohmann::json j;
        file >> j;  // Throws if the file isn't valid JSON

        if (!j.is_object())
            throw std::runtime_error("Not a settings file: " + Core::Strings::WideToUtf8(path.wstring()));

        return j.get<AppSettings>();
    }

    void SettingsManager::Save(const std::filesystem::path& path, const AppSettings& settings)
    {
        std::filesystem::create_directories(path.parent_path());

        std::ofstream file(path);

        if (!file)
            throw std::runtime_error(
                "Failed to open settings file: " + Core::Strings::WideToUtf8(path.wstring()));

        nlohmann::json j = settings;
        file << std::setw(2) << j;

        if (!file)
            throw std::runtime_error(
                "Failed to write settings file: " + Core::Strings::WideToUtf8(path.wstring()));
    }
}