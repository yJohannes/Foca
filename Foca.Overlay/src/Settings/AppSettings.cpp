#include "pch.h"
#include "AppSettings.h"

#include "JsonReader.h"


namespace Foca::Settings
{
    namespace
    {
        // Assigned hotkey -> object, no hotkey -> explicit null.
        json hotkey_to_json(const std::optional<Hotkey>& hotkey)
        {
            return hotkey ? json(*hotkey) : json(nullptr);
        }
    }

    std::string GetHotkeyString(const Hotkey& hotkey)
    {
        std::string s = "";
        s += hotkey.win ? "Win + " : "";
        s += hotkey.ctrl ? "Ctrl + " : "";
        s += hotkey.shift ? "Shift + " : "";
        s += hotkey.alt ? "Alt + " : "";
        s += hotkey.key;
        return s;
    }

    std::pair<UINT, UINT> ParseHotkeyWin(const Hotkey& hotkey)
    {
        UINT modifiers = 0;

        if (hotkey.ctrl)  modifiers |= MOD_CONTROL;
        if (hotkey.shift) modifiers |= MOD_SHIFT;
        if (hotkey.alt)   modifiers |= MOD_ALT;
        if (hotkey.win)   modifiers |= MOD_WIN;

        UINT vk = hotkey.key;

        //UINT vk = 0;

        //if (hotkey.key.size() == 1)
        //{
        //    vk = static_cast<UINT>(std::toupper(
        //        static_cast<unsigned char>(hotkey.key[0])));
        //}

        return { modifiers, vk };
    }


    //-------------------------------------------------
    // Hotkey
    //-------------------------------------------------

    void to_json(json& j, const Hotkey& h)
    {
        j = {
            {"ctrl", h.ctrl},
            {"shift", h.shift},
            {"alt", h.alt},
            {"win", h.win},
            {"key", h.key}
        };
    }

    void from_json(const json& j, Hotkey& h)
    {
        h.ctrl = j.value("ctrl", false);
        h.shift = j.value("shift", false);
        h.alt = j.value("alt", false);
        h.win = j.value("win", false);
        h.key = j.value("key", 0);
    }

    //-------------------------------------------------
    // HotkeySettings
    //-------------------------------------------------

    void to_json(json& j, const HotkeySettings& h)
    {
        j = {
            {"quit", hotkey_to_json(h.quit)},
            {"toggle_overlay", hotkey_to_json(h.toggle_overlay)},
            // {"toggle_click_through", hotkey_to_json(h.toggle_click_through)}
        };
    }

    void from_json(const json& j, HotkeySettings& h)
    {
        JsonReader::ReadHotkey(j, "quit", [&](const auto& hotkey) { h.quit = hotkey; });
        JsonReader::ReadHotkey(j, "toggle_overlay", [&](const auto& hotkey) { h.toggle_overlay = hotkey; });
        // JsonReader::ReadHotkey(j, "toggle_click_through", [&](const auto& hotkey) { h.toggle_click_through = hotkey; });
    }

    //-------------------------------------------------
    // SystemSettings
    //-------------------------------------------------

    void to_json(json& j, const SystemSettings& s)
    {
        j = {
            {"hotkeys", s.hotkeys},
            {"language", s.language},
            {"theme", s.theme},
            {"launch_on_startup", s.launch_on_startup},
            {"auto_check_for_updates", s.auto_check_for_updates},
            {"auto_update", s.auto_update}
        };
    }

    void from_json(const json& j, SystemSettings& s)
    {
        JsonReader::ReadSection<HotkeySettings>(j, "hotkeys", s.hotkeys);
        JsonReader::Read(j, "language", s.language);
        JsonReader::Read(j, "theme", s.theme);
        JsonReader::Read(j, "launch_on_startup", s.launch_on_startup);
        JsonReader::Read(j, "auto_check_for_updates", s.auto_check_for_updates);
        JsonReader::Read(j, "auto_update", s.auto_update);
    }

    //-------------------------------------------------
    // WindowSettings
    //-------------------------------------------------

    void to_json(json& j, const WindowSettings& w)
    {
        j = {
            {"x", w.x},
            {"y", w.y},
            {"width", w.width},
            {"height", w.height}
        };
    }

    void from_json(const json& j, WindowSettings& w)
    {
        JsonReader::Read(j, "x", w.x);
        JsonReader::Read(j, "y", w.y);
        JsonReader::Read(j, "width", w.width);
        JsonReader::Read(j, "height", w.height);
    }

    //-------------------------------------------------
    // OverlaySettings
    //-------------------------------------------------

    void to_json(json& j, const OverlaySettings& s)
    {
        j = {
            {"backdrop_material", s.backdrop_material},
            {"acrylic_opacity", s.acrylic_opacity},
            {"overlay_opacity", s.overlay_opacity},
            {"theme", s.theme},
            {"dark_mode_color", s.dark_mode_color},
            {"light_mode_color", s.light_mode_color},
            {"click_through", s.click_through}
        };
    }

    void from_json(const json& j, OverlaySettings& s)
    {
        JsonReader::Read(j, "backdrop_material", s.backdrop_material);
        JsonReader::ReadOpacity(j, "acrylic_opacity", s.acrylic_opacity);
        JsonReader::ReadOpacity(j, "overlay_opacity", s.overlay_opacity);
        JsonReader::Read(j, "theme", s.theme);
        JsonReader::ReadColor(j, "dark_mode_color", s.dark_mode_color);
        JsonReader::ReadColor(j, "light_mode_color", s.light_mode_color);
        JsonReader::Read(j, "click_through", s.click_through);
    }

    //-------------------------------------------------
    // Settings
    //-------------------------------------------------

    void to_json(json& j, const AppSettings& s)
    {
        j = {
            {"version", s.version},
            {"overlay", s.overlay},
            {"system", s.system},
            {"window", s.window}
        };
    }

    void from_json(const json& j, AppSettings& s)
    {
        JsonReader::Read(j, "version", s.version);
        JsonReader::ReadSection<OverlaySettings>(j, "overlay", s.overlay);
        JsonReader::ReadSection<SystemSettings>(j, "system", s.system);
        JsonReader::ReadSection<WindowSettings>(j, "window", s.window);
    }
}
