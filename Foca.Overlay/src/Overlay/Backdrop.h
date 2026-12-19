#pragma once

#include <Windows.h>

#include "Settings/AppSettings.h"
#include "Theme/Mode.h"


namespace Foca::Backdrop
{
    using Opacity = decltype(Foca::Settings::OverlaySettings::acrylic_opacity);

    struct Options
    {
		Foca::Theme::Mode theme = Foca::Theme::Mode::System;
        COLORREF light_color = RGB(255, 255, 255);
        COLORREF dark_color = RGB(32, 32, 32);
        Material material = Material::Acrylic;
        Opacity  acrylic_opacity = Opacity{};
		Opacity  backdrop_opacity = Opacity{};

        COLORREF TintColor() const;
    };

    class Builder
    {
    public:
        Builder& ThemeMode(Foca::Theme::Mode theme) { options_.theme = theme;   return *this; }
        Builder& LightColor(COLORREF color) { options_.light_color = color;     return *this; }
        Builder& DarkColor(COLORREF color) { options_.dark_color = color;      return *this; }
        Builder& BackdropMaterial(Material m) { options_.material = m;            return *this; }
        Builder& AcrylicOpacity(Opacity value) { options_.acrylic_opacity = value; return *this; }
        Builder& BackdropOpacity(Opacity value) { options_.backdrop_opacity = value; return *this; }

        Builder& FromSettings(const Foca::Settings::OverlaySettings& settings);

        Options Build() const { return options_; }
        void    Apply(HWND hwnd) const;

    private:
        Options options_{};
    };

    void Apply(HWND hwnd, const Options& options);

    // Backwards-compatible entry point.
    void Apply(HWND hwnd, const Foca::Settings::OverlaySettings& settings);
}