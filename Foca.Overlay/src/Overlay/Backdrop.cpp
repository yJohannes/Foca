#include "pch.h"
#include "Backdrop.h"

#include "CompositionAPI.h"
#include "Theme/SystemTheme.h"
#include "Theme/Mode.h"
#include "Core/Color.h"

#pragma comment(lib, "dwmapi.lib")

// DWM attributes not always present in older SDK headers.
#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif


namespace Foca::Backdrop
{
    namespace
    {
        Foca::Overlay::AccentState ToAccentState(Material material)
        {
            switch (material)
            {
            case Material::DwmBlur: return Foca::Overlay::AccentState::EnableBlurBehind;
            case Material::Acrylic: return Foca::Overlay::AccentState::EnableAcrylicBlurBehind;
            case Material::Opaque:
            default:                return Foca::Overlay::AccentState::Disabled;
            }
        }
    }

    COLORREF Options::TintColor() const
	{
		return Foca::Theme::IsDark(theme) ? dark_color : light_color;
	}

    Builder& Builder::FromSettings(const Foca::Settings::OverlaySettings& settings)
    {
        options_.theme = settings.theme;
        options_.light_color = Foca::Core::ParseHexColor(settings.light_mode_color).value_or(options_.light_color);
        options_.dark_color = Foca::Core::ParseHexColor(settings.dark_mode_color).value_or(options_.dark_color);
        options_.material = settings.backdrop_material;
        options_.acrylic_opacity = settings.acrylic_opacity;
		options_.backdrop_opacity = settings.overlay_opacity;
        return *this;
    }

    void Builder::Apply(HWND hwnd) const
    {
        Foca::Backdrop::Apply(hwnd, options_);
    }

    void Apply(HWND hwnd, const Options& options)
    {
        const BOOL dark = Foca::Theme::IsDark(options.theme) ? TRUE : FALSE;
        ::DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));

        // Extend the frame so the accent policy can paint behind the client area.
        MARGINS margins{ 0, 0, 0, 0 };
        ::DwmExtendFrameIntoClientArea(hwnd, &margins);

        Foca::Overlay::CompositionApi::SetAccentPolicy(
            hwnd,
            ToAccentState(options.material),
            options.TintColor(),
            options.acrylic_opacity);

        ::InvalidateRect(hwnd, nullptr, FALSE); // Force a redraw so the overlay color is applied.

        BYTE alpha = static_cast<BYTE>((options.backdrop_opacity * 255 + 50) / 100); // Round to nearest integer

        if (!::SetLayeredWindowAttributes(hwnd, 0, alpha, LWA_ALPHA))
        {
            //FOCA_LOG_ERROR("Failed to SetLayeredWindowAttributes.");
        }

    }

    void Apply(HWND hwnd, const Foca::Settings::OverlaySettings& settings)
    {
        Builder().FromSettings(settings).Apply(hwnd);
    }
}

/* Usage examples:

   // From settings (same behavior as before):
   Foca::Backdrop::Apply(hwnd, settings);

   // Fully manual:
   Foca::Backdrop::Builder()
       .UseDarkMode(true)
       .LightColor(RGB(245, 245, 245))
       .DarkColor(RGB(20, 20, 20))
       .BackdropMaterial(Foca::Backdrop::Material::Acrylic)
       .AcrylicOpacity(180)
       .Apply(hwnd);

   // Settings as a base, then override one thing:
   Foca::Backdrop::Builder()
       .FromSettings(settings)
       .BackdropMaterial(Foca::Backdrop::Material::DwmBlur)
       .Apply(hwnd);
*/
