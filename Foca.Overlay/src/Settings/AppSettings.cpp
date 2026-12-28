#include "pch.h"
#include "AppSettings.h"

#include "JsonReader.h"


namespace Foca::Settings
{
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

        return { modifiers, vk };
    }


    void ApplyPatch(AppSettings& settings, const json& patch)
    {
        if (patch.is_object())
            from_json(patch, settings);
        else
            FOCA_LOG_WARN("Ignoring a settings patch that isn't an object: {}", patch.dump());
    }

    void from_json(const json& j, Hotkey& h)
    {
        h.ctrl = j.value("ctrl", false);
        h.shift = j.value("shift", false);
        h.alt = j.value("alt", false);
        h.win = j.value("win", false);
        h.key = j.value("key", 0);
    }

    void from_json(const json& j, HotkeySettings& h)
    {
        JsonReader::ReadHotkey(j, "quit", h.quit);
        JsonReader::ReadHotkey(j, "toggle_overlay", h.toggle_overlay);
        JsonReader::ReadHotkey(j, "toggle_layer", h.toggle_layer);
        // JsonReader::ReadHotkey(j, "toggle_click_through", h.toggle_click_through);
    }

    void from_json(const json& j, SystemSettings& s)
    {
        JsonReader::ReadSection(j, "hotkeys", s.hotkeys);
        JsonReader::Read(j, "language", s.language);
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
        JsonReader::Read(j, "fade", s.fade);
        JsonReader::Read(j, "undimmed_screens", s.undimmed_screens);
    }

    void from_json(const json& j, AppSettings& s)
    {
        JsonReader::ReadSection(j, "overlay", s.overlay);
        JsonReader::ReadSection(j, "system", s.system);
    }
}
