#include "pch.h"
#include "SettingsSync.h"

#include "Settings.h"
#include "Core/Log.h"


namespace Foca::Settings
{
    void SettingsSync::Apply(
        Settings& settings,
        const SettingsPatch& patch
    )
    {

        if (patch.overlay)
        {
            const auto& p = *patch.overlay;
            ApplyIfPresent(settings.overlay.overlayOpacity, p.overlayOpacity);
            ApplyIfPresent(settings.overlay.backdropMaterial, p.backdropMaterial);
            ApplyIfPresent(settings.overlay.acrylicOpacity, p.acrylicOpacity);
            ApplyIfPresent(settings.overlay.theme, p.theme);
            ApplyIfPresent(settings.overlay.darkModeColor, p.darkModeColor);
            ApplyIfPresent(settings.overlay.lightModeColor, p.lightModeColor);
            ApplyIfPresent(settings.overlay.clickThrough, p.clickThrough);
        }

        if (patch.system)
        {
            const auto& system = *patch.system;

            if (system.hotkeys)
            {
                const auto& hotkeys = *system.hotkeys;

                if (hotkeys.quit)
                {
                    const auto& quit = *hotkeys.quit;

                    ApplyIfPresent(settings.system.hotkeys.quit.win, quit.win);
                    ApplyIfPresent(settings.system.hotkeys.quit.ctrl, quit.ctrl);
                    ApplyIfPresent(settings.system.hotkeys.quit.shift, quit.shift);
                    ApplyIfPresent(settings.system.hotkeys.quit.alt, quit.alt);
                    ApplyIfPresent(settings.system.hotkeys.quit.key, quit.key);
                }

                if (hotkeys.toggleOverlay)
                {
                    const auto& toggle = *hotkeys.toggleOverlay;

                    ApplyIfPresent(settings.system.hotkeys.toggleOverlay.win, toggle.win);
                    ApplyIfPresent(settings.system.hotkeys.toggleOverlay.ctrl, toggle.ctrl);
                    ApplyIfPresent(settings.system.hotkeys.toggleOverlay.shift, toggle.shift);
                    ApplyIfPresent(settings.system.hotkeys.toggleOverlay.alt, toggle.alt);
                    ApplyIfPresent(settings.system.hotkeys.toggleOverlay.key, toggle.key);
                }
            }

            ApplyIfPresent(settings.system.language, system.language);
            ApplyIfPresent(settings.system.theme, system.theme);
            ApplyIfPresent(settings.system.launchOnStartup, system.launchOnStartup);
            ApplyIfPresent(settings.system.autoCheckForUpdates, system.autoCheckForUpdates);
            ApplyIfPresent(settings.system.autoUpdate, system.autoUpdate);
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