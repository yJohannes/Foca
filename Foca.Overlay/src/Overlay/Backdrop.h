#pragma once

#include <Windows.h>

#include <Settings/Settings.h>


namespace Foca::Backdrop
{
    enum class Material : std::uint8_t
    {
        DwmBlur = 0,
        Acrylic = 1,
        Opaque = 2
    };

    // Same type as the settings field, so the builder never narrows/widens it.
    using Opacity = decltype(Foca::Settings::OverlaySettings::acrylic_opacity);

    // Plain, fully-resolved description of how the backdrop should look.
    struct Options
    {
        bool     use_dark_mode = false;
        COLORREF light_color = RGB(255, 255, 255);
        COLORREF dark_color = RGB(32, 32, 32);
        Material material = Material::Acrylic;
        Opacity  acrylic_opacity = Opacity{};

        COLORREF TintColor() const { return use_dark_mode ? dark_color : light_color; }
    };

    // Fluent builder: chain setters, then Build() or Apply().
    class Builder
    {
    public:
        Builder& UseDarkMode(bool value) { options_.use_dark_mode = value;   return *this; }
        Builder& LightColor(COLORREF color) { options_.light_color = color;     return *this; }
        Builder& DarkColor(COLORREF color) { options_.dark_color = color;      return *this; }
        Builder& BackdropMaterial(Material m) { options_.material = m;            return *this; }
        Builder& AcrylicOpacity(Opacity value) { options_.acrylic_opacity = value; return *this; }

        // Seeds every field from the app settings (resolves System theme too).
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