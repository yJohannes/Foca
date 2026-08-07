#pragma once

#include <filesystem>

#include "Settings.h"


namespace Foca::Settings
{
    class SettingsManager
    {
    public:
        static Settings Load(const std::filesystem::path& path);
        static void Save(const std::filesystem::path& path, const Settings& settings);
    };
}