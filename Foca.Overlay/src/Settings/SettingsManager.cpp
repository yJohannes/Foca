#include "pch.h"
#include "SettingsManager.h"

#include <fstream>
#include <iomanip>


namespace Foca::Settings
{
    AppSettings SettingsManager::Load(const std::filesystem::path& path)
    {
        if (!std::filesystem::exists(path))
            return {};

        std::ifstream file(path);

        if (!file)
        {
            throw std::system_error(
                static_cast<int>(::GetLastError()),
                std::system_category(),
                "Failed to open settings file: " + path.string());
        }
        nlohmann::json j;
        file >> j;  // May throw

        return j.get<AppSettings>();   // May throw
    }

    void SettingsManager::Save(const std::filesystem::path& path, const AppSettings& settings)
    {
        std::filesystem::create_directories(path.parent_path());

        std::ofstream file(path);

        if (!file)
            throw std::runtime_error(
                "Failed to open settings file: " + path.string());

        nlohmann::json j = settings;
        file << std::setw(2) << j;

        if (!file)
            throw std::runtime_error(
                "Failed to write settings file: " + path.string());
    }
}