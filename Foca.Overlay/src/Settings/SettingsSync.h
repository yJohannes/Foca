#pragma once

#include <optional>

#include "SettingsPatch.h"

namespace Foca::Settings
{
    struct AppSettings;

    class SettingsSync
    {
    public:
        static void Apply(AppSettings& settings, const SettingsPatch& delta);
        static SettingsPatch Parse(std::string_view message);
    };

    template<typename T>
    void ApplyIfPresent(T& destination, const std::optional<T>& source)
    {
        if (source)
            destination = *source;
    }
}