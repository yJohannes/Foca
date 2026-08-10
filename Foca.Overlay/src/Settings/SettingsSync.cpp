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
        if (!patch.overlay)
            return;

        const auto& p = *patch.overlay;

        ApplyIfPresent(settings.overlay.backdropMaterial, p.backdropMaterial);
        ApplyIfPresent(settings.overlay.acrylicOpacity, p.acrylicOpacity);
        ApplyIfPresent(settings.overlay.overlayOpacity, p.overlayOpacity);
        ApplyIfPresent(settings.overlay.theme, p.theme);
        ApplyIfPresent(settings.overlay.darkModeColor, p.darkModeColor);
        ApplyIfPresent(settings.overlay.lightModeColor, p.lightModeColor);
        ApplyIfPresent(settings.overlay.clickThrough, p.clickThrough);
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