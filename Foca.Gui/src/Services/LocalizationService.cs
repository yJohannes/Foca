using System;
using System.IO;
using System.Threading.Tasks;
using Windows.Storage;
using WinUI3Localizer;

using Foca.Core;
using Foca.Helpers;
using Foca.Settings;

namespace Foca.Services;

/// <summary>
/// Sets up the texts. The localizer reads them from a normal folder, so the files
/// that come with the app are first copied to the app's data folder.
/// </summary>
public sealed class LocalizationService : ILocalizationService
{
    private static readonly string[] ResourceFiles =
    [
        "Resources.resw",
        "MainWindow.resw",
        "HomePage.resw",
        "LayersPage.resw",
        "OverlayPage.resw",
        "SystemPage.resw",
        "AboutPage.resw",
        "HotkeyPicker.resw"
    ];

    public string GetLocalizedString(string key) => Localizer.Get().GetLocalizedString(key);

    public Task SetLanguageAsync(string language) => Localizer.Get().SetLanguage(language);

    /// <summary>Call this once, before any window is created.</summary>
    public static async Task InitializeAsync(SystemSettings settings)
    {
        StorageFolder stringsFolder = await GetStringsFolderAsync();
        Log.Debug($"Localizer folder: {stringsFolder.Path}");

        foreach (string language in AppLanguage.Supported)
            foreach (string file in ResourceFiles)
                await CopyIfNewerAsync(stringsFolder, language, file);

        string current = AppLanguage.Resolve(settings.Language);

        // Replace an unsupported value, so the System page can show the choice.
        if (settings.Language != AppLanguage.System)
            settings.Language = current;

        await new LocalizerBuilder()
            .AddStringResourcesFolderForLanguageDictionaries(stringsFolder.Path)
            .SetOptions(options => options.DefaultLanguage = current)
            .Build();

        Log.Info($"Localizer ready, language: {current} (setting: {settings.Language})");
    }

    private static async Task<StorageFolder> GetStringsFolderAsync()
    {
        string parent = RuntimeHelper.IsPackaged
            ? ApplicationData.Current.LocalFolder.Path
            : Paths.GetDataDirectory();

        Directory.CreateDirectory(parent);

        StorageFolder folder = await StorageFolder.GetFolderFromPathAsync(parent);
        return await folder.CreateFolderAsync("Strings", CreationCollisionOption.OpenIfExists);
    }

    private static async Task CopyIfNewerAsync(StorageFolder stringsFolder, string language, string fileName)
    {
        StorageFolder languageFolder = await stringsFolder.CreateFolderAsync(language, CreationCollisionOption.OpenIfExists);

        StorageFile appFile = await GetAppFileAsync(Path.Combine(stringsFolder.Name, language, fileName));
        IStorageItem? copy = await languageFolder.TryGetItemAsync(fileName);

        if (copy is null || await GetModifiedDateAsync(appFile) > await GetModifiedDateAsync(copy))
            await appFile.CopyAsync(languageFolder, fileName, NameCollisionOption.ReplaceExisting);
    }

    private static async Task<StorageFile> GetAppFileAsync(string relativePath)
        => RuntimeHelper.IsPackaged
            ? await StorageFile.GetFileFromApplicationUriAsync(new Uri($"ms-appx:///{relativePath}"))
            : await StorageFile.GetFileFromPathAsync(Path.Combine(AppContext.BaseDirectory, relativePath));

    private static async Task<DateTimeOffset> GetModifiedDateAsync(IStorageItem item)
        => (await item.GetBasicPropertiesAsync()).DateModified;
}
