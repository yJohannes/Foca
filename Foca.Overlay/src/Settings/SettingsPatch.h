#pragma once

#include <optional>
#include <string>
#include <vector>

#include "nlohmann/json.hpp"

#include "AppSettings.h"
#include "Theme/Mode.h"
#include "Overlay/Material.h"


namespace Foca::Settings
{
    using json = nlohmann::json;


    struct OverlaySettingsPatch
    {
        std::optional<Foca::Backdrop::Material> backdrop_material;
        std::optional<int> acrylic_opacity;
        std::optional<int> overlay_opacity;
        std::optional<Foca::Theme::Mode> theme;
        std::optional<std::string> dark_mode_color;
        std::optional<std::string> light_mode_color;
        std::optional<bool> click_through;
        std::optional<std::vector<std::string>> undimmed_screens; // replaces the whole list
    };

    // A hotkey is replaced as a whole.
    // hotkey has a value -> replace, empty -> remove the hotkey.
    struct HotkeyChange
    {
        std::optional<Hotkey> hotkey;
    };

    struct HotkeySettingsPatch
    {
        // Empty optional = key absent from the patch = leave unchanged.
        std::optional<HotkeyChange> quit;
        std::optional<HotkeyChange> toggle_overlay;
        // std::optional<HotkeyChange> toggle_click_through;
    };

    struct SystemSettingsPatch
    {
        std::optional<HotkeySettingsPatch> hotkeys;

        std::optional<std::string> language;
        std::optional<Foca::Theme::Mode> theme;

        std::optional<bool> launch_on_startup;
        std::optional<bool> auto_check_for_updates;
        std::optional<bool> auto_update;
    };

    struct WindowSettingsPatch
    {
        std::optional<int> x;
        std::optional<int> y;
        std::optional<int> width;
        std::optional<int> height;
    };

    struct SettingsPatch
    {
        std::optional<OverlaySettingsPatch> overlay;
        std::optional<SystemSettingsPatch> system;
        std::optional<WindowSettingsPatch> window;
    };


    void from_json(const json& j, OverlaySettingsPatch& p);
    void from_json(const json& j, HotkeySettingsPatch& p);
    void from_json(const json& j, SystemSettingsPatch& p);
    void from_json(const json& j, WindowSettingsPatch& p);
    void from_json(const json& j, SettingsPatch& p);
}
