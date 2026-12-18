using System;
using System.Threading.Tasks;
using Microsoft.UI.Xaml;

using Foca.Core;
using Foca.Helpers;
using Foca.Services;
using Foca.Settings;

namespace Foca;

public partial class App : Application
{
    public MainWindow MainWindow { get; private set; } = null!;

    public static MainWindow MainWindowStatic => ((App)Current).MainWindow;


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
        }
    }
