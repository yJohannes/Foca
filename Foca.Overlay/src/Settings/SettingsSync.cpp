#include "pch.h"
#include "SettingsSync.h"

#include "AppSettings.h"
#include "Core/Color.h"
#include "Core/Log.h"


namespace Foca::Settings
{
    namespace
    {
        void ApplyHotkeyChange(
            std::optional<Hotkey>& destination,
            const std::optional<HotkeyChange>& change)
        {
            if (change)
                destination = change->hotkey; // empty = hotkey removed
        }

        // An invalid color is skipped, so the stored colors can always be parsed.
        void ApplyColorIfValid(
            std::string& destination,
            const std::optional<std::string>& color)
        {
            if (!color)
                return;

            if (!Foca::Core::ParseHexColor(*color))
            {
                FOCA_LOG_WARN("Ignoring invalid color '{}'. Expected #RRGGBB.", *color);
                return;
            }

            destination = *color;
        }
    }

    void SettingsSync::Apply(
        AppSettings& settings,
        const SettingsPatch& patch
    )
    {
        if (patch.overlay)
        {
            const auto& overlay = *patch.overlay;
            ApplyIfPresent(settings.overlay.overlay_opacity, overlay.overlay_opacity);
            ApplyIfPresent(settings.overlay.backdrop_material, overlay.backdrop_material);
            ApplyIfPresent(settings.overlay.acrylic_opacity, overlay.acrylic_opacity);
            ApplyIfPresent(settings.overlay.theme, overlay.theme);
            ApplyColorIfValid(settings.overlay.dark_mode_color, overlay.dark_mode_color);
            ApplyColorIfValid(settings.overlay.light_mode_color, overlay.light_mode_color);
            ApplyIfPresent(settings.overlay.click_through, overlay.click_through);
        }

        if (patch.system)
        {
            const auto& system = *patch.system;

            if (system.hotkeys)
            {
                const auto& hotkeys = *system.hotkeys;
                auto& target = settings.system.hotkeys;

                ApplyHotkeyChange(target.quit, hotkeys.quit);
                ApplyHotkeyChange(target.toggle_overlay, hotkeys.toggle_overlay);
                // ApplyHotkeyChange(target.toggle_click_through, hotkeys.toggle_click_through);
            }

            ApplyIfPresent(settings.system.language, system.language);
            ApplyIfPresent(settings.system.theme, system.theme);
            ApplyIfPresent(settings.system.launch_on_startup, system.launch_on_startup);
            ApplyIfPresent(settings.system.auto_check_for_updates, system.auto_check_for_updates);
            ApplyIfPresent(settings.system.auto_update, system.auto_update);
        }
    }

    SettingsPatch SettingsSync::Parse(std::string_view message)
    {
        try
        {
            return nlohmann::json::parse(message).get<SettingsPatch>();
        }
        catch (const nlohmann::json::parse_error& e)
        {
            FOCA_LOG_ERROR("Failed to parse message patch: {}", e.what());
            return {};
        }
    }
}
