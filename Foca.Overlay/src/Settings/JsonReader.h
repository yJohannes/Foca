#pragma once

#include <algorithm>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "nlohmann/json.hpp"

#include "AppSettings.h"
#include "Core/Color.h"
#include "Core/Log.h"


/*
 * Reads single values from the settings file and from patches.
 *
 * A missing or invalid value leaves the setting as it was, so one bad value never
 * affects the others: a setting in the file keeps its default, and a patch leaves it unchanged.
 */
namespace Foca::Settings::JsonReader
{
    template<typename T>
    bool IsValid(const json& value)
    {
        if constexpr (std::is_same_v<T, bool>)
            return value.is_boolean();
        else if constexpr (std::is_same_v<T, int>)
            return value.is_number_unsigned()
                ? std::in_range<int>(value.get<uint64_t>())
                : value.is_number_integer() && std::in_range<int>(value.get<int64_t>());
        else if constexpr (std::is_enum_v<T>)
            // An unknown text is read as the first enum value, so check that it converts back.
            return value.is_string() && json(value.get<T>()) == value;
        else if constexpr (std::is_same_v<T, std::vector<std::string>>)
            return value.is_array()
                && std::ranges::all_of(value, [](const json& item) { return item.is_string(); });
        else
        {
            static_assert(std::is_same_v<T, std::string>);
            return value.is_string();
        }
    }

    template<>
    inline bool IsValid<Hotkey>(const json& value)
    {
        if (!value.is_object())
            return false;

        // A hotkey is read as a whole: without one of its modifiers it would be a different hotkey.
        for (const char* modifier : { "ctrl", "shift", "alt", "win" })
        {
            if (const auto it = value.find(modifier); it != value.end() && !it->is_boolean())
                return false;
        }

        const auto key = value.find("key");
        return key != value.end() && IsValid<int>(*key) && key->get<int>() >= 1 && key->get<int>() <= 254;
    }

    inline void LogInvalid(const char* key, const json& value)
    {
        FOCA_LOG_WARN("Ignoring invalid setting '{}': {}", key, value.dump());
    }

    template<typename T>
    std::optional<T> Find(const json& j, const char* key)
    {
        const auto it = j.find(key);

        if (it == j.end())
            return std::nullopt;

        if (!IsValid<T>(*it))
        {
            LogInvalid(key, *it);
            return std::nullopt;
        }

        return it->get<T>();
    }

    template<typename T>
    void Read(const json& j, const char* key, T& destination)
    {
        if (auto value = Find<T>(j, key))
            destination = std::move(*value);
    }

    /// Limited to 0-100.
    inline void ReadOpacity(const json& j, const char* key, int& destination)
    {
        if (const auto value = Find<int>(j, key))
        {
            const int opacity = std::clamp(*value, 0, 100);

            if (opacity != *value)
                FOCA_LOG_WARN("Setting '{}' is {}. Using {}.", key, *value, opacity);

            destination = opacity;
        }
    }

    /// Only #RRGGBB, so the stored colors can always be parsed.
    inline void ReadColor(const json& j, const char* key, std::string& destination)
    {
        if (const auto value = Find<std::string>(j, key))
        {
            if (Foca::Core::ParseHexColor(*value))
                destination = *value;
            else
                LogInvalid(key, *value);
        }
    }

    /// Null means no hotkey. A hotkey is replaced as a whole.
    inline void ReadHotkey(const json& j, const char* key, std::optional<Hotkey>& destination)
    {
        const auto it = j.find(key);

        if (it != j.end() && it->is_null())
            destination.reset();
        else if (auto hotkey = Find<Hotkey>(j, key))
            destination = std::move(hotkey);
    }

    /// Reads onto the section, so what the JSON leaves out stays as it was.
    template<typename Section>
    void ReadSection(const json& j, const char* key, Section& destination)
    {
        const auto it = j.find(key);

        if (it == j.end())
            return;

        if (it->is_object())
            from_json(*it, destination);
        else
            LogInvalid(key, *it);
    }
}
