using System;
using System.Threading.Tasks;
using Microsoft.UI.Xaml;

using Foca.Core;
using Foca.Helpers;
using Foca.Services;
using Foca.Settings;
using Foca.Views;

namespace Foca;

public partial class App : Application
{
    public MainWindow MainWindow { get; private set; } = null!;

    public static MainWindow MainWindowStatic => ((App)Current).MainWindow;

    public App()
    {
        RegisterExceptionLogging();

        Log.Info($"Foca starting. Packaged={RuntimeHelper.IsPackaged}, BaseDir={AppContext.BaseDirectory}");
        AppDomain.CurrentDomain.ProcessExit += (_, _) => Log.Info("Foca.Gui process exiting.");

        InitializeComponent();
    }

    protected override async void OnLaunched(LaunchActivatedEventArgs args)
    {
        try
        {
            Log.Info("OnLaunched: loading settings.");
            ServiceLocator.Settings = await SettingsService.LoadAsync(Paths.GetSettingsFile());

            Log.Info("OnLaunched: initializing localizer.");
            await LocalizationService.InitializeAsync(ServiceLocator.Settings.Current.System);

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

    private void RegisterExceptionLogging()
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
    }
}
