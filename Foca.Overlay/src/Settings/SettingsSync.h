#pragma once

#include <optional>

#include "SettingsPatch.h"

namespace Foca::Settings
{
    struct Settings;

    class SettingsSync
    {
    public:
        static void Apply(Settings& settings, const SettingsPatch& delta);
        static SettingsPatch Parse(std::string_view message);
    };

    template<typename T>
    void ApplyIfPresent(T& destination, const std::optional<T>& source)
    {
        if (source)
            destination = *source;
    }
}