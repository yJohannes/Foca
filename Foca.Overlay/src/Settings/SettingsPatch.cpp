#include "pch.h"
#include "SettingsPatch.h"


namespace Foca::Settings
{
    namespace
    {
        void read_hotkey_change(
            const json& j,
            const char* key,
            std::optional<HotkeyChange>& destination)
        {
            auto it = j.find(key);

            if (it == j.end())
                return; // absent: unchanged

            HotkeyChange change;

            if (!it->is_null())
                change.hotkey = it->get<Hotkey>(); // object: replace; null: stays empty = remove

            destination = change;
        }
    }

    void from_json(const json& j, OverlaySettingsPatch& p)
    {
        if (j.contains("backdrop_material"))
            p.backdrop_material = j["backdrop_material"].get<Foca::Backdrop::Material>();

        if (j.contains("overlay_opacity"))
            p.overlay_opacity = j["overlay_opacity"].get<int>();

        if (j.contains("acrylic_opacity"))
            p.acrylic_opacity = j["acrylic_opacity"].get<int>();

        if (j.contains("theme"))
            p.theme = j["theme"].get<Foca::Theme::Mode>();

        if (j.contains("dark_mode_color"))
            p.dark_mode_color = j["dark_mode_color"].get<std::string>();

        if (j.contains("light_mode_color"))
            p.light_mode_color = j["light_mode_color"].get<std::string>();

        if (j.contains("click_through"))
            p.click_through = j["click_through"].get<bool>();
    }

    void from_json(const json& j, HotkeySettingsPatch& p)
    {
        read_hotkey_change(j, "quit", p.quit);
        read_hotkey_change(j, "toggle_overlay", p.toggle_overlay);
        // read_hotkey_change(j, "toggle_click_through", p.toggle_click_through);
    }

    void from_json(const json& j, SystemSettingsPatch& p)
    {
        if (j.contains("hotkeys"))
            p.hotkeys = j["hotkeys"].get<HotkeySettingsPatch>();

        if (j.contains("language"))
            p.language = j["language"].get<std::string>();

        if (j.contains("theme"))
            p.theme = j["theme"].get<Foca::Theme::Mode>();

        if (j.contains("launch_on_startup"))
            p.launch_on_startup = j["launch_on_startup"].get<bool>();

        if (j.contains("auto_check_for_updates"))
            p.auto_check_for_updates = j["auto_check_for_updates"].get<bool>();

        if (j.contains("auto_update"))
            p.auto_update = j["auto_update"].get<bool>();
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
