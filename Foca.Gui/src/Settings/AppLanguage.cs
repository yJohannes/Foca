using System;
using System.Collections.Generic;
using System.Linq;
using Windows.System.UserProfile;

namespace Foca.Settings;

/// <summary>Turns the language setting into a language the app has texts for.</summary>
public static class AppLanguage
{
    /// <summary>Setting value for "use the same language as Windows".</summary>
    public const string System = "system";

    private const string Fallback = "en-US";

    public static IReadOnlyList<string> Supported { get; } = new[] { "en-US", "fi-FI" };

    public static string Resolve(string? setting)
        => Resolve(setting, GlobalizationPreferences.Languages);

    /// <param name="windowsLanguages">The user's Windows languages, most preferred first.</param>
    public static string Resolve(string? setting, IEnumerable<string> windowsLanguages)
    {
        if (setting != System)
            return Supported.Contains(setting) ? setting! : Fallback;

        // Compare only the language part, so that en-GB gets English too.
        return windowsLanguages
            .Select(windows => Supported.FirstOrDefault(s => LanguagePart(s) == LanguagePart(windows)))
            .FirstOrDefault(match => match is not null) ?? Fallback;
    }

    private static string LanguagePart(string tag) => tag.Split('-')[0].ToLowerInvariant();
}
