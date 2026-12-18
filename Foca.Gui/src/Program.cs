using System;
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Threading;
using System.Threading.Tasks;
using Microsoft.UI.Dispatching;
using Microsoft.UI.Xaml;
using Microsoft.Windows.AppLifecycle;
using Microsoft.Windows.ApplicationModel.DynamicDependency;

using Foca;
using Foca.Core;
using Foca.Helpers;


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

    [DllImport("kernel32.dll", CharSet = CharSet.Unicode)]
    private static extern IntPtr CreateEvent(
    IntPtr lpEventAttributes, bool bManualReset,
    bool bInitialState, string? lpName);

    [DllImport("kernel32.dll")]
    private static extern bool SetEvent(IntPtr hEvent);

    [DllImport("ole32.dll")]
    private static extern uint CoWaitForMultipleObjects(
        uint dwFlags, uint dwMilliseconds, uint nHandles,
        IntPtr[] pHandles, out uint dwIndex);

    [DllImport("user32.dll")]
    static extern bool SetForegroundWindow(IntPtr hWnd);

    [DllImport("kernel32.dll")]
    private static extern bool CloseHandle(IntPtr hObject);

    private const uint RedirectTimeoutMs = 10_000;

    // Do the redirection on another thread, and use a non-blocking
    // wait method to wait for the redirection to complete.
    public static void RedirectActivationTo(AppActivationArguments args,
                                            AppInstance keyInstance)
    {
        IntPtr done = CreateEvent(IntPtr.Zero, true, false, null);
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
                SetEvent(done);
            }
        });

        // The time limit covers a running instance that doesn't respond.
        const uint CWMO_DEFAULT = 0;
        uint result = CoWaitForMultipleObjects(
           CWMO_DEFAULT, RedirectTimeoutMs, 1,
           [done], out _);

        if (result == 0)
            CloseHandle(done);
        else // The task may still signal the event, so leave closing it to process exit.
            Log.Warning($"No answer from the running instance (0x{result:X8}).");

        try
        {
            // Bring the window to the foreground
            using Process process = Process.GetProcessById((int)keyInstance.ProcessId);
            SetForegroundWindow(process.MainWindowHandle);
        }
        catch (Exception ex) when (ex is ArgumentException or InvalidOperationException)
        {
            Log.Warning($"The running instance has already exited: {ex.Message}");
        }
    }
}
