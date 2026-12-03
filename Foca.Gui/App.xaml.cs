    using Microsoft.UI.Xaml;
    using System;
    using System.IO;
    using System.Runtime.CompilerServices;
    using System.Threading.Tasks;
    using Windows.Storage;
    using WinUI3Localizer;

    using Foca;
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
                UnhandledException += (_, e) =>
                {
                    Log.Critical($"WinUI unhandled exception: {e.Exception}");
                    Log.Critical($"WinUI unhandled exception message: {e.Message}");
                    // Leave e.Handled as false so the app still crashes visibly;
                    // set it to true only if you want to try to survive.
                };

                AppDomain.CurrentDomain.UnhandledException += (_, e) =>
                {
                    Log.Critical($"AppDomain unhandled exception (terminating={e.IsTerminating}): {e.ExceptionObject}");
                };

                TaskScheduler.UnobservedTaskException += (_, e) =>
                {
                    Log.Error($"Unobserved task exception: {e.Exception}");
                    e.SetObserved();
                };

                Log.Info($"Foca starting. Packaged={RuntimeHelper.IsPackaged}, BaseDir={AppContext.BaseDirectory}");


                InitializeComponent();

                AppDomain.CurrentDomain.ProcessExit += (_, _) =>
                {
                    Log.Info("Process exiting.");
                    Cleanup();
                };
            }

            public static MainWindow MainWindowStatic =>
                ((App)Application.Current).MainWindow;

            /// <summary>
            /// Invoked when the application is launched.
            /// </summary>
            /// <param name="args">Details about the launch request and process.</param>
            protected override async void OnLaunched(LaunchActivatedEventArgs args)
            {
                try
                {
                    Log.Info("OnLaunched: loading settings.");
                    ServiceLocator.Settings = await SettingsManager.LoadAsync(Paths.GetSettingsFile());

                    Log.Info("OnLaunched: initializing localizer.");
                    await InitializeLocalizer();

                    Log.Info("OnLaunched: creating main window.");
                    MainWindow = new MainWindow();
                    MainWindow.Activate();
                    Log.Info("OnLaunched: done.");
                }
                catch (Exception ex)
                {
                    // async void swallows context, so log here explicitly, then rethrow so it still surfaces.
                    Log.Critical($"OnLaunched failed: {ex}");
                    throw;
                }
            }
            private async Task InitializeLocalizer()
            {
                string localFolderPath;

                if (RuntimeHelper.IsPackaged)
                {
                    localFolderPath = ApplicationData.Current.LocalFolder.Path;
                }
                else
                {
                    localFolderPath = Path.Combine(
                        Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
                        "Foca");
                    Directory.CreateDirectory(localFolderPath);
                }
                StorageFolder localFolder = await StorageFolder.GetFolderFromPathAsync(localFolderPath);
                StorageFolder stringsFolder = await localFolder.CreateFolderAsync(
                  "Strings",
                   CreationCollisionOption.OpenIfExists);

                Log.Debug($"Localizer folder: {stringsFolder.Path}");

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


                Log.Info($"Localizer ready, default language: {ServiceLocator.Settings.System.Language}");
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
                if (RuntimeHelper.IsPackaged)
                {
                    Uri resourcesFileUri = new($"ms-appx:///{filePath}");
                    return await StorageFile.GetFileFromApplicationUriAsync(resourcesFileUri);
                }

                string fullPath = Path.Combine(AppContext.BaseDirectory, filePath);
                return await StorageFile.GetFileFromPathAsync(fullPath);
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
