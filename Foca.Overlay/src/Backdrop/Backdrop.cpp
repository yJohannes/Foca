#include "pch.h"
//#include <dwmapi.h>
#include "Backdrop.h"


#include "Win32/CompositionApi.h"
#include "Theme/SystemTheme.h"
#include "Theme/Mode.h"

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
    void Apply(HWND hwnd,const Foca::Settings::Settings& settings)
    {
		BOOL dark =
            settings.overlay.theme == Foca::Theme::Mode::Dark
            || (settings.overlay.theme == Foca::Theme::Mode::System
                && Foca::Theme::SystemTheme::PrefersDarkMode());

        DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));

        // 3. Extend the frame so the accent policy can paint behind the client area.
        MARGINS margins{ 0, 0, 0, 0 };
        DwmExtendFrameIntoClientArea(hwnd, &margins);

        COLORREF tint = dark
            ? Foca::Settings::ParseHexColor(settings.overlay.darkModeColor)
            : Foca::Settings::ParseHexColor(settings.overlay.lightModeColor);

        auto state = Win32::AccentState::Disabled;

        switch (settings.overlay.backdropMaterial)
        {
        case Material::DwmBlur:
            state = Foca::Win32::AccentState::EnableBlurBehind;
            break;

        case Material::Acrylic:
            state = Foca::Win32::AccentState::EnableAcrylicBlurBehind;
            break;

        case Material::Opaque:
            state = Foca::Win32::AccentState::Disabled;
            break;
        }

        Foca::Win32::CompositionApi::SetAccentPolicy(hwnd, state, tint, settings.overlay.acrylicOpacity);
		InvalidateRect(hwnd, nullptr, FALSE); // Force a redraw so the overlay color is added.
    }
}
