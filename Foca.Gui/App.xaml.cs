using System;
using System.IO;

using Microsoft.UI.Xaml;
using System.Threading.Tasks;
using Windows.Storage;
using WinUI3Localizer;

using Foca.Core;
using Foca.Services;


namespace Foca
{
    /// <summary>
    /// Provides application-specific behavior to supplement the default Application class.
    /// </summary>
    public partial class App : Application
    {
        public static ILocalizer Localizer { get; private set; } = null!;
        public MainWindow MainWindow { get; private set; } = null!;


        /// <summary>
        /// Initializes the singleton application object.  This is the first line of authored code
        /// executed, and as such is the logical equivalent of main() or WinMain().
        /// </summary>
        public App()
        {
            InitializeComponent();

            AppDomain.CurrentDomain.ProcessExit += (_, _) => Cleanup();
        }

        public static MainWindow MainWindowStatic =>
            ((App)Application.Current).MainWindow;

        /// <summary>
        /// Invoked when the application is launched.
        /// </summary>
        /// <param name="args">Details about the launch request and process.</param>
        protected override async void OnLaunched(LaunchActivatedEventArgs args)
        {
            ServiceLocator.Settings = await SettingsManager.LoadAsync(Paths.GetSettingsFile());

            await InitializeLocalizer();

            MainWindow = new MainWindow();
            MainWindow.Activate();
        }

        private async Task InitializeLocalizer()
        {

            // Initialize a "Strings" folder in the "LocalFolder" for the packaged app.
            StorageFolder localFolder = ApplicationData.Current.LocalFolder;
            StorageFolder stringsFolder = await localFolder.CreateFolderAsync(
              "Strings",
               CreationCollisionOption.OpenIfExists);

            // Create string resources file from app resources if doesn't exists.
            string resourceFileName = "Resources.resw";
            await MakeSureStringResourceFileExists(stringsFolder, "en-US", resourceFileName);
            await MakeSureStringResourceFileExists(stringsFolder, "fi-FI", resourceFileName);

            resourceFileName = "MainWindow.resw";
            await MakeSureStringResourceFileExists(stringsFolder, "en-US", resourceFileName);
            await MakeSureStringResourceFileExists(stringsFolder, "fi-FI", resourceFileName);

            resourceFileName = "HomePage.resw";
            await MakeSureStringResourceFileExists(stringsFolder, "en-US", resourceFileName);
            await MakeSureStringResourceFileExists(stringsFolder, "fi-FI", resourceFileName);

            resourceFileName = "LayersPage.resw";
            await MakeSureStringResourceFileExists(stringsFolder, "en-US", resourceFileName);
            await MakeSureStringResourceFileExists(stringsFolder, "fi-FI", resourceFileName);

            resourceFileName = "OverlayPage.resw";
            await MakeSureStringResourceFileExists(stringsFolder, "en-US", resourceFileName);
            await MakeSureStringResourceFileExists(stringsFolder, "fi-FI", resourceFileName);

            resourceFileName = "SystemPage.resw";
            await MakeSureStringResourceFileExists(stringsFolder, "en-US", resourceFileName);
            await MakeSureStringResourceFileExists(stringsFolder, "fi-FI", resourceFileName);

            resourceFileName = "HotkeyPicker.resw";
            await MakeSureStringResourceFileExists(stringsFolder, "en-US", resourceFileName);
            await MakeSureStringResourceFileExists(stringsFolder, "fi-FI", resourceFileName);

            ILocalizer localizer = await new LocalizerBuilder()
                .AddStringResourcesFolderForLanguageDictionaries(stringsFolder.Path)
                .SetOptions(options =>
                {

                    string savedLanguage = ServiceLocator.Settings.System.Language;

                    if (savedLanguage != "en-US" && savedLanguage != "fi-FI")
                    {
                        savedLanguage = "en-US";
                        ServiceLocator.Settings.System.Language = savedLanguage;

                        // Save settings to persistent storage here.
                        // It already happens on shutdown and if not then this happens again
                        // NVM it happened anyway SOMEWHERE on app startup. Ok.
                    }

                    options.DefaultLanguage = savedLanguage;
                })
                .Build();
        }

        private static async Task MakeSureStringResourceFileExists(StorageFolder stringsFolder, string language, string resourceFileName)
        {
            StorageFolder languageFolder = await stringsFolder.CreateFolderAsync(
                desiredName: language,
                CreationCollisionOption.OpenIfExists);

            string appResourceFilePath = Path.Combine(stringsFolder.Name, language, resourceFileName);
            StorageFile appResourceFile = await LoadStringResourcesFileFromAppResource(appResourceFilePath);

            IStorageItem? localResourceFile = await languageFolder.TryGetItemAsync(resourceFileName);

            if (localResourceFile is null ||
                (await GetModifiedDate(appResourceFile)) > (await GetModifiedDate(localResourceFile)))
            {
                _ = await appResourceFile.CopyAsync(
                    destinationFolder: languageFolder,
                    desiredNewName: appResourceFile.Name,
                    option: NameCollisionOption.ReplaceExisting);
            }
        }

        private static async Task<StorageFile> LoadStringResourcesFileFromAppResource(string filePath)
        {
            Uri resourcesFileUri = new($"ms-appx:///{filePath}");
            return await StorageFile.GetFileFromApplicationUriAsync(resourcesFileUri);
        }

        private static async Task<DateTimeOffset> GetModifiedDate(IStorageItem file)
        {
            return (await file.GetBasicPropertiesAsync()).DateModified;
        }

        private void Cleanup()
        {
        }
    }
}
