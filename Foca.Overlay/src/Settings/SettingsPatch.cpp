#include "pch.h"
#include "SettingsPatch.h"


namespace Foca::Settings
{
    void from_json(const json& j, OverlaySettingsPatch& p)
    {
        if (j.contains("backdropMaterial"))
            p.backdropMaterial = j["backdropMaterial"].get<Foca::Backdrop::Material>();

        if (j.contains("overlayOpacity"))
            p.overlayOpacity = j["overlayOpacity"].get<int>();

        if (j.contains("acrylicOpacity"))
            p.acrylicOpacity = j["acrylicOpacity"].get<int>();

        if (j.contains("theme"))
            p.theme = j["theme"].get<Foca::Theme::Mode>();

        if (j.contains("darkModeColor"))
            p.darkModeColor = j["darkModeColor"].get<std::string>();

        if (j.contains("lightModeColor"))
            p.lightModeColor = j["lightModeColor"].get<std::string>();

        if (j.contains("clickThrough"))
            p.clickThrough = j["clickThrough"].get<bool>();
    }

    void from_json(const json& j, HotkeyPatch& p)
    {
        if (j.contains("ctrl"))
            p.ctrl = j["ctrl"].get<bool>();

        if (j.contains("shift"))
            p.shift = j["shift"].get<bool>();

        if (j.contains("alt"))
            p.alt = j["alt"].get<bool>();

        if (j.contains("win"))
            p.win = j["win"].get<bool>();

        if (j.contains("key"))
            p.key = j["key"].get<std::string>();
    }

    void from_json(const json& j, HotkeySettingsPatch& p)
    {
        if (j.contains("quit"))
            p.quit = j["quit"].get<HotkeyPatch>();

        if (j.contains("toggleOverlay"))
            p.toggleOverlay = j["toggleOverlay"].get<HotkeyPatch>();

        if (j.contains("toggleClickThrough"))
            p.toggleClickThrough = j["toggleClickThrough"].get<HotkeyPatch>();
    }

    void from_json(const json& j, SystemSettingsPatch& p)
    {
        if (j.contains("hotkeys"))
            p.hotkeys = j["hotkeys"].get<HotkeySettingsPatch>();

        if (j.contains("language"))
            p.language = j["language"].get<std::string>();

        if (j.contains("theme"))
            p.theme = j["theme"].get<Foca::Theme::Mode>();

        if (j.contains("launchOnStartup"))
            p.launchOnStartup = j["launchOnStartup"].get<bool>();

        if (j.contains("autoCheckForUpdates"))
            p.autoCheckForUpdates = j["autoCheckForUpdates"].get<bool>();

        if (j.contains("autoUpdate"))
            p.autoUpdate = j["autoUpdate"].get<bool>();
    }

    void from_json(const json& j, WindowSettingsPatch& p)
    {
        if (j.contains("x"))
            p.x = j["x"].get<int>();

        if (j.contains("y"))
            p.y = j["y"].get<int>();

        if (j.contains("width"))
            p.width = j["width"].get<int>();

        if (j.contains("height"))
            p.height = j["height"].get<int>();
    }

    void from_json(const json& j, SettingsPatch& p)
    {
        if (j.contains("overlay"))
            p.overlay = j["overlay"].get<OverlaySettingsPatch>();

        if (j.contains("system"))
            p.system = j["system"].get<SystemSettingsPatch>();

        if (j.contains("window"))
            p.window = j["window"].get<WindowSettingsPatch>();
    }
}