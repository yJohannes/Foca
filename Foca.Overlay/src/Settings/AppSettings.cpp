#include "pch.h"
#include "AppSettings.h"

#include "Overlay/Material.h"
#include "Core/Log.h"


namespace Foca::Settings
{
    namespace
    {
        // Assigned hotkey -> object, no hotkey -> explicit null.
        json hotkey_to_json(const std::optional<Hotkey>& hotkey)
        {
            return hotkey ? json(*hotkey) : json(nullptr);
        }

        // Key missing -> fallback (default), explicit null -> no hotkey.
        std::optional<Hotkey> hotkey_from_json(
            const json& j,
            const char* key,
            const std::optional<Hotkey>& fallback)
        {
            auto it = j.find(key);

            if (it == j.end())
                return fallback;

            if (it->is_null())
                return std::nullopt;

            return it->get<Hotkey>();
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
        const HotkeySettings defaults{};

        h.quit = hotkey_from_json(j, "quit", defaults.quit);
        h.toggle_overlay = hotkey_from_json(j, "toggle_overlay", defaults.toggle_overlay);
        // h.toggle_click_through = hotkey_from_json(j, "toggle_click_through", defaults.toggle_click_through);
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
        s.hotkeys = j.value("hotkeys", HotkeySettings{});
        s.language = j.value("language", std::string("en-US"));
        s.theme = j.value("theme", Foca::Theme::Mode::System);
        s.launch_on_startup = j.value("launch_on_startup", false);
        s.auto_check_for_updates = j.value("auto_check_for_updates", true);
        s.auto_update = j.value("auto_update", true);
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
        s.backdrop_material = j.value("backdrop_material", Foca::Backdrop::Material::Acrylic);
        s.acrylic_opacity = j.value("acrylic_opacity", 50);
        s.overlay_opacity = j.value("overlay_opacity", 50);
        s.theme = j.value("theme", Foca::Theme::Mode::System);
        s.dark_mode_color = j.value("dark_mode_color", "#000000");
        s.light_mode_color = j.value("light_mode_color", "#FFFFFF");
        s.click_through = j.value("click_through", true);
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
        s.version = j.value("version", std::string("1.0.0"));
        s.overlay = j.value("overlay", OverlaySettings{});
        s.system = j.value("system", SystemSettings{});
        s.window = j.value("window", WindowSettings{});
    }
}
