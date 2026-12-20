#include "pch.h"
#include "SettingsPatch.h"

#include "JsonReader.h"


namespace Foca::Settings
{
    void from_json(const json& j, OverlaySettingsPatch& p)
    {
        JsonReader::Read(j, "backdrop_material", p.backdrop_material);
        JsonReader::ReadOpacity(j, "acrylic_opacity", p.acrylic_opacity);
        JsonReader::ReadOpacity(j, "overlay_opacity", p.overlay_opacity);
        JsonReader::Read(j, "theme", p.theme);
        JsonReader::ReadColor(j, "dark_mode_color", p.dark_mode_color);
        JsonReader::ReadColor(j, "light_mode_color", p.light_mode_color);
        JsonReader::Read(j, "click_through", p.click_through);
        JsonReader::Read(j, "undimmed_screens", p.undimmed_screens);
    }

    void from_json(const json& j, HotkeySettingsPatch& p)
    {
        JsonReader::ReadHotkey(j, "quit", [&](const auto& hotkey) { p.quit = HotkeyChange{ hotkey }; });
        JsonReader::ReadHotkey(j, "toggle_overlay", [&](const auto& hotkey) { p.toggle_overlay = HotkeyChange{ hotkey }; });
        // JsonReader::ReadHotkey(j, "toggle_click_through", [&](const auto& hotkey) { p.toggle_click_through = HotkeyChange{ hotkey }; });
    }

    void from_json(const json& j, SystemSettingsPatch& p)
    {
        JsonReader::ReadSection<HotkeySettingsPatch>(j, "hotkeys", p.hotkeys);
        JsonReader::Read(j, "language", p.language);
        JsonReader::Read(j, "theme", p.theme);
        JsonReader::Read(j, "launch_on_startup", p.launch_on_startup);
        JsonReader::Read(j, "auto_check_for_updates", p.auto_check_for_updates);
        JsonReader::Read(j, "auto_update", p.auto_update);
    }

    void from_json(const json& j, WindowSettingsPatch& p)
    {
        JsonReader::Read(j, "x", p.x);
        JsonReader::Read(j, "y", p.y);
        JsonReader::Read(j, "width", p.width);
        JsonReader::Read(j, "height", p.height);
    }

    void from_json(const json& j, SettingsPatch& p)
    {
        JsonReader::ReadSection<OverlaySettingsPatch>(j, "overlay", p.overlay);
        JsonReader::ReadSection<SystemSettingsPatch>(j, "system", p.system);
        JsonReader::ReadSection<WindowSettingsPatch>(j, "window", p.window);
    }
}
