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

    // The values below are the only defaults. Keep them the same as the GUI's AppSettings.cs.

    struct OverlaySettings
    {
        Foca::Backdrop::Material backdrop_material = Foca::Backdrop::Material::Opaque;

        int acrylic_opacity = 50;
        int overlay_opacity = 30;

        Foca::Theme::Mode theme = Foca::Theme::Mode::System;

        std::string dark_mode_color = "#333333";
        std::string light_mode_color = "#000000";

        bool click_through = true;
        bool fade = true; // when the dimming turns on or off

        // See Windowing::Screen::id. A list of what not to dim, so a new screen is dimmed.
        std::vector<std::string> undimmed_screens;
    };

    struct Hotkey
    {
        bool ctrl{};
        bool shift{};
        bool alt{};
        bool win{};
        int key{};
    };

    struct HotkeySettings
    {
        // std::nullopt = no hotkey assigned.
        std::optional<Hotkey> quit = Hotkey{ true, false, true, false, 81 };
        std::optional<Hotkey> toggle_overlay = Hotkey{ true, false, true, false, 84 };
        // std::optional<Hotkey> toggle_click_through = Hotkey{ true, false, true, false, 75 };
    };

    struct SystemSettings
    {
        HotkeySettings hotkeys;

        std::string language = "en-US";

        Foca::Theme::Mode theme = Foca::Theme::Mode::System;

        bool launch_on_startup = false;

        bool show_getting_started = true; // only the GUI uses it
    };

    struct WindowSettings
    {
        int x = -1;
        int y = -1;
        int width = 1040;
        int height = 1280;
    };

    struct AppSettings
    {
        std::string version = "1.0.0";

        OverlaySettings overlay;
        SystemSettings system;
        WindowSettings window;
    };

    std::pair<UINT, UINT> ParseHotkeyWin(const Hotkey& hotkey);
    std::string GetHotkeyString(const Hotkey& hotkey);

    void to_json(json& j, const Hotkey& h);
    void from_json(const json& j, Hotkey& h);

    void to_json(json& j, const HotkeySettings& h);
    void from_json(const json& j, HotkeySettings& h);

    void to_json(json& j, const SystemSettings& s);
    void from_json(const json& j, SystemSettings& s);

    void to_json(json& j, const WindowSettings& w);
    void from_json(const json& j, WindowSettings& w);

    void to_json(json& j, const OverlaySettings& s);
    void from_json(const json& j, OverlaySettings& s);

    void to_json(json& j, const AppSettings& s);
    void from_json(const json& j, AppSettings& s);
}
