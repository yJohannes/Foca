using System;
using System.Diagnostics;
using System.Threading;
using System.Threading.Tasks;
using Microsoft.UI.Dispatching;
using Microsoft.UI.Xaml;
using Microsoft.Windows.AppLifecycle;
using Microsoft.Windows.ApplicationModel.DynamicDependency;

using Foca.Core;
using Foca.Helpers;
using Foca.Interop;

namespace Foca;

public class Program
{
    [STAThread]
    static int Main(string[] args)
    {
        // If the app is not packaged, we need to bootstrap the WinRT environment.
        // The value 0x00020000 is the version of the Windows SDK that we are targeting
        bool bootstrapped = false;

        if (!RuntimeHelper.IsPackaged)
        {
            Bootstrap.Initialize(0x00020000); // see note below
            bootstrapped = true;
        }

        try
        {
            WinRT.ComWrappersSupport.InitializeComWrappers();
            bool isRedirect = DecideRedirection();

            if (!isRedirect)
            {
                Application.Start((p) =>
                {
                    var context = new DispatcherQueueSynchronizationContext(
                        DispatcherQueue.GetForCurrentThread());
                    SynchronizationContext.SetSynchronizationContext(context);
                    _ = new App();
                });
            }
        }
        finally
        {
            if (bootstrapped)
                Bootstrap.Shutdown();
        }

        return 0;
    }

    private static bool DecideRedirection()
    {
        bool isRedirect = false;
        AppActivationArguments args = AppInstance.GetCurrent().GetActivatedEventArgs();
        ExtendedActivationKind kind = args.Kind;
        AppInstance keyInstance = AppInstance.FindOrRegisterForKey("Foca.Gui");

        if (keyInstance.IsCurrent)
        {
            keyInstance.Activated += OnActivated;
        }
        else
        {
            isRedirect = true;
            RedirectActivationTo(args, keyInstance);
        }

        return isRedirect;
    }
    
    private static void OnActivated(object? sender, AppActivationArguments args)
    {
        ExtendedActivationKind kind = args.Kind;
    }

    private const uint RedirectTimeoutMs = 10_000;

    // Do the redirection on another thread, and use a non-blocking
    // wait method to wait for the redirection to complete.
    public static void RedirectActivationTo(AppActivationArguments args,
                                            AppInstance keyInstance)
    {
        IntPtr done = Win32.CreateEvent(IntPtr.Zero, true, false, null);
        Task.Run(() =>
        {
            try
            {
                keyInstance.RedirectActivationToAsync(args).AsTask().Wait();
            }
            catch (Exception ex)
            {
                Log.Error("Failed to hand over to the running instance", ex);
            }
            finally
            {
                // Always signal, or this process would keep waiting.
                Win32.SetEvent(done);
            }
        });

        // The time limit covers a running instance that doesn't respond.
        const uint CWMO_DEFAULT = 0;
        uint result = Win32.CoWaitForMultipleObjects(
           CWMO_DEFAULT, RedirectTimeoutMs, 1,
           [done], out _);

        if (result == 0)
            Win32.CloseHandle(done);
        else // The task may still signal the event, so leave closing it to process exit.
            Log.Warning($"No answer from the running instance (0x{result:X8}).");

        try
        {
            // Bring the window to the foreground
            using Process process = Process.GetProcessById((int)keyInstance.ProcessId);
            Win32.SetForegroundWindow(process.MainWindowHandle);
        }
        catch (Exception ex) when (ex is ArgumentException or InvalidOperationException)
        {
            Log.Warning($"The running instance has already exited: {ex.Message}");
        }
    }
}
