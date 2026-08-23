#include "pch.h"

#include "Settings.h"

#include "Core/Log.h"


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

        //UINT vk = 0;

        //if (hotkey.key.size() == 1)
        //{
        //    vk = static_cast<UINT>(std::toupper(
        //        static_cast<unsigned char>(hotkey.key[0])));
        //}

        return { modifiers, vk };
    }

    COLORREF ParseHexColor(std::string_view hex)
    {
        if (hex.size() != 7 || hex[0] != '#')
        {
            FOCA_LOG_ERROR("Invalid color format: '{}'. Expected format is '#RRGGBB'.", hex);
            throw std::invalid_argument("Invalid color format.");
        }

        auto parse = [](std::string_view s)
            {
                return static_cast<BYTE>(std::stoul(std::string(s), nullptr, 16));
            };

        BYTE r = parse(hex.substr(1, 2));
        BYTE g = parse(hex.substr(3, 2));
        BYTE b = parse(hex.substr(5, 2));

        return RGB(r, g, b);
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
        h.key = j.value("key", 0); // no key, 
    }

    //-------------------------------------------------
    // HotkeySettings
    //-------------------------------------------------

    void to_json(json& j, const HotkeySettings& h)
    {
        j = {
            {"quit", h.quit},
            {"toggleOverlay", h.toggleOverlay},
            {"toggleClickThrough", h.toggleClickThrough}
        };
    }

    void from_json(const json& j, HotkeySettings& h)
    {
        h.quit = j.value("quit", Hotkey{});
        h.toggleOverlay = j.value("toggleOverlay", Hotkey{});
        h.toggleClickThrough = j.value("toggleClickThrough", Hotkey{});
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
            {"launchOnStartup", s.launchOnStartup},
            {"autoCheckForUpdates", s.autoCheckForUpdates},
            {"autoUpdate", s.autoUpdate}
        };
    }

    void from_json(const json& j, SystemSettings& s)
    {
        s.hotkeys = j.value("hotkeys", HotkeySettings{});
        s.language = j.value("language", std::string("en-US"));
        s.theme = j.value("theme", Foca::Theme::Mode::System);
        s.launchOnStartup = j.value("launchOnStartup", false);
        s.autoCheckForUpdates = j.value("autoCheckForUpdates", true);
        s.autoUpdate = j.value("autoUpdate", true);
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
        w.x = j.value("x", 0);
        w.y = j.value("y", 0);
        w.width = j.value("width", 1040);
        w.height = j.value("height", 1280);
    }

    //-------------------------------------------------
    // OverlaySettings
    //-------------------------------------------------

    void to_json(json& j, const OverlaySettings& s)
    {
        j = {
            {"backdropMaterial", s.backdropMaterial},
            {"acrylicOpacity", s.acrylicOpacity},
            {"overlayOpacity", s.overlayOpacity},
            {"theme", s.theme},
            {"darkModeColor", s.darkModeColor},
            {"lightModeColor", s.lightModeColor},
            {"clickThrough", s.clickThrough}
        };
    }

    void from_json(const json& j, OverlaySettings& s)
    {
        s.backdropMaterial = j.value("backdropMaterial", Foca::Backdrop::Material::Acrylic);
        s.acrylicOpacity = j.value("acrylicOpacity", 50);
        s.overlayOpacity = j.value("overlayOpacity", 50);
        s.theme = j.value("theme", Foca::Theme::Mode::System);
        s.darkModeColor = j.value("darkModeColor", "#000000");
        s.lightModeColor = j.value("lightModeColor", "#FFFFFF");
        s.clickThrough = j.value("clickThrough", true);
    }

    //-------------------------------------------------
    // Settings
    //-------------------------------------------------

    void to_json(json& j, const Settings& s)
    {
        j = {
            {"version", s.version},
            {"overlay", s.overlay},
            {"system", s.system},
            {"window", s.window}
        };
    }

    void from_json(const json& j, Settings& s)
    {
        s.version = j.value("version", std::string("1.0.0"));
        s.overlay = j.value("overlay", OverlaySettings{});
        s.system = j.value("system", SystemSettings{});
        s.window = j.value("window", WindowSettings{});
    }
}