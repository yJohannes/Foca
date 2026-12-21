#pragma once

#include <filesystem>

#include "AppSettings.h"


namespace Foca::Settings
{
    class SettingsManager
    {
    public:
        /// The GUI writes the file. The overlay only reads it, when it starts.
        static AppSettings Load(const std::filesystem::path& path);
    };
}