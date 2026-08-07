#pragma once

#include <optional>

#include "nlohmann/json.hpp"

#include "Settings.h"
#include "Theme/Mode.h"
#include "Backdrop/Material.h"


namespace Foca::Settings
{
    using json = nlohmann::json;


    struct OverlaySettingsPatch
    {
        std::optional<Foca::Backdrop::Material> backdropMaterial;
        std::optional<int> acrylicOpacity;
        std::optional<int> overlayOpacity;
        std::optional<Foca::Theme::Mode> theme;
        std::optional<std::string> darkModeColor;
        std::optional<std::string> lightModeColor;
        std::optional<bool> clickThrough;
    };

    struct HotkeyPatch
    {
        std::optional<bool> ctrl;
        std::optional<bool> shift;
        std::optional<bool> alt;
        std::optional<bool> win;
        std::optional<std::string> key;
    };

    struct HotkeySettingsPatch
    {
        std::optional<HotkeyPatch> quit;
        std::optional<HotkeyPatch> toggleOverlay;
        std::optional<HotkeyPatch> toggleClickThrough;
    };

    struct SystemSettingsPatch
    {
        std::optional<HotkeySettingsPatch> hotkeys;

        std::optional<std::string> language;
        std::optional<Foca::Theme::Mode> theme;

        std::optional<bool> launchOnStartup;
        std::optional<bool> autoCheckForUpdates;
        std::optional<bool> autoUpdate;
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
    void from_json(const json& j, HotkeyPatch& p);
    void from_json(const json& j, HotkeySettingsPatch& p);
    void from_json(const json& j, SystemSettingsPatch& p);
    void from_json(const json& j, SettingsPatch& p);
    void from_json(const json& j, WindowSettingsPatch& p);
    void from_json(const json& j, SettingsPatch& p);
}