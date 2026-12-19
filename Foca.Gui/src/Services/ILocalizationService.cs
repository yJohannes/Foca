using System.Threading.Tasks;

namespace Foca.Services;

public interface ILocalizationService
{
    /// <param name="key">File and name, such as "/SystemPage/ImportFailedTitle".</param>
    string GetLocalizedString(string key);

    /// <param name="language">A language the app has texts for, such as "en-US".</param>
    Task SetLanguageAsync(string language);
}
