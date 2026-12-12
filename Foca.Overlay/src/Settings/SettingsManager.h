#pragma once

#include <filesystem>

#include "AppSettings.h"


namespace Foca::Settings
{
    class SettingsManager
    {
    public:
        static AppSettings Load(const std::filesystem::path& path);
        static void Save(const std::filesystem::path& path, const AppSettings& settings);
    };
}