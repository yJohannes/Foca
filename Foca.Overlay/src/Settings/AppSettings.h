#pragma once

#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <windows.h>

#include "nlohmann/json.hpp"

#include "Overlay/Material.h"
#include "Theme/Mode.h"


namespace Foca::Backdrop
{
    NLOHMANN_JSON_SERIALIZE_ENUM(
        Material,
        {
            {Material::Acrylic, "acrylic"},
            {Material::DwmBlur, "dwm_blur"},
            {Material::Opaque,  "opaque"},
        })
}

namespace Foca::Theme
{
    NLOHMANN_JSON_SERIALIZE_ENUM(
        Mode,
        {
            {Mode::System, "system"},
            {Mode::Light,  "light"},
            {Mode::Dark,   "dark"},
        })
}


namespace Foca::Settings
{
    using json = nlohmann::json;

    // Only what the overlay uses. The GUI owns the settings file and the rest of it: the
    // overlay never writes the file, so it ignores what it doesn't know.
    //
    // The values below are the only defaults. Keep them the same as the GUI's AppSettings.cs.

    struct OverlaySettings
    {
        Foca::Backdrop::Material backdrop_material = Foca::Backdrop::Material::Opaque;

        int acrylic_opacity = 50;
        int overlay_opacity = 30;

        Foca::Theme::Mode theme = Foca::Theme::Mode::System;

        std::string dark_mode_color = "#000000";
        std::string light_mode_color = "#000000";

        bool click_through = true;
        bool fade = true; // when the dimming turns on or off

        // See Windowing::Screen::id. A list of what not to dim, so a new screen is dimmed.
        std::vector<std::string> undimmed_screens;

        bool operator==(const OverlaySettings&) const = default;
    };

    struct Hotkey
    {
        bool ctrl{};
        bool shift{};
        bool alt{};
        bool win{};
        int key{};

        bool operator==(const Hotkey&) const = default;
    };

    struct HotkeySettings
    {
        // std::nullopt = no hotkey assigned.
        std::optional<Hotkey> quit = Hotkey{ true, false, true, false, 81 };
        std::optional<Hotkey> toggle_overlay = Hotkey{ true, false, true, false, 84 };
        std::optional<Hotkey> toggle_layer; // not assigned until the user picks one
        // std::optional<Hotkey> toggle_click_through = Hotkey{ true, false, true, false, 75 };

        bool operator==(const HotkeySettings&) const = default;
    };

    struct SystemSettings
    {
        HotkeySettings hotkeys;
        std::string language = "en-US"; // of the tray menu, see GetTrayTexts()

        bool operator==(const SystemSettings&) const = default;
    };

    struct AppSettings
    {
        OverlaySettings overlay;
        SystemSettings system;

        bool operator==(const AppSettings&) const = default;
    };

    std::pair<UINT, UINT> ParseHotkeyWin(const Hotkey& hotkey);
    std::string GetHotkeyString(const Hotkey& hotkey);

    /// Applies a change from the GUI: the same JSON as the settings file, with only what changed.
    /// A value that is missing or invalid leaves that setting as it is, and the rest still applies.
    void ApplyPatch(AppSettings& settings, const json& patch);

    // Reading checks each value on its own, so it is written out by hand. It reads onto the
    // object it is given, which is what lets a patch change only some of the settings.
    void from_json(const json& j, Hotkey& h);
    void from_json(const json& j, HotkeySettings& h);
    void from_json(const json& j, SystemSettings& s);
    void from_json(const json& j, OverlaySettings& s);
    void from_json(const json& j, AppSettings& s);

    // Writing is only for the tests and the log. A missing hotkey is written as null.
    NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_ONLY_SERIALIZE(Hotkey, ctrl, shift, alt, win, key)
    NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_ONLY_SERIALIZE(HotkeySettings, quit, toggle_overlay, toggle_layer)
    NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_ONLY_SERIALIZE(SystemSettings, hotkeys, language)
    NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_ONLY_SERIALIZE(
        OverlaySettings,
        backdrop_material, acrylic_opacity, overlay_opacity, theme,
        dark_mode_color, light_mode_color, click_through, fade, undimmed_screens)
    NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_ONLY_SERIALIZE(AppSettings, overlay, system)
}
