using Foca.Settings;

namespace Foca.Services;

/// <summary>Changes the theme of the app itself, not of the overlay.</summary>
public interface IThemeService
{
    void SetTheme(Mode theme);
}
