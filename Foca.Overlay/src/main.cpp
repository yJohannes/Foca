#include "pch.h"

#include "TrayIcon.h"
#include "Core/Log.h"
#include "Core/Paths.h"
#include "Core/SingleInstance.h"
#include "Overlay/OverlayWindow.h"

#ifdef _DEBUG
#include <thread>

#include "DebugGUI/platform/window.h"
#include "DebugGUI/app/application.h"

#endif // _DEBUG

static std::atomic<bool> g_quitRequested{false};
static DWORD g_mainThreadId = GetCurrentThreadId();

static void OpenSettings()
{
    // Option A: launch the GUI exe (unpackaged WinUI3)
    // ::ShellExecuteW(nullptr, L"open", L"C:\\Path\\To\\Foca.exe", L"--settings",
                //   nullptr, SW_SHOWNORMAL);

    // Option B: custom protocol registered by the GUI (also works if packaged)
    // ShellExecuteW(nullptr, L"open", L"foca://settings", nullptr, nullptr, SW_SHOWNORMAL);
}

static void QuitFoca()
{
    g_quitRequested = true;
    ::PostThreadMessageW(g_mainThreadId, WM_QUIT, 0, 0); // or SetEvent(...) etc.
}

int WINAPI wWinMain(HINSTANCE hinstance, HINSTANCE, LPWSTR, int)
{
    Foca::Core::Log::Initialize(Foca::Core::Paths::GetLogFile());

    Foca::Core::SingleInstance instance
    {
        Foca::Core::SingleInstanceType::Local,
        L"Foca.Overlay"
    };

    if (instance.AlreadyRunning())
    {
		FOCA_LOG_INFO("Another instance of Foca.Overlay is already running. Exiting.");
        return 0;
    }

    // Ensured GLFW doesn't break stuff
    ::SetProcessDpiAwarenessContext(
        DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    Foca::Overlay::OverlayWindow window{};

    if (!window.Create(hinstance))
    {
        FOCA_LOG_CRITICAL("Failed to create overlay window.");
        return EXIT_FAILURE;
    }


    Foca::TrayIcon tray;
    // tray.SetIcon(::LoadIconW(hinstance, MAKEINTRESOURCEW(IDI_FOCA)))
    tray
        .SetTooltip(L"Foca")
        .SetDefaultAction(OpenSettings)               // optional: left click
        .AddItem(L"Settings", OpenSettings)
        .AddSeparator()
        .AddItem(L"Quit Foca", QuitFoca);

    if (!tray.Start())
    {
        // log; overlay can still run without a tray icon
    }

 #ifdef _DEBUG
    Foca::Debug::Window debugWindow;

    std::jthread debugThread([&](std::stop_token stop)
    {
        if (!debugWindow.Initialize())
        {
            FOCA_LOG_ERROR("Failed to create debug window.");
            return;
        }

        Foca::Debug::Application debugApp(debugWindow);
        debugApp.Run();
    });
 #endif

#ifdef _DEBUG
    int exit_code = window.RunMessageLoop();
    tray.Stop();
    return exit_code;
#else
    try
    {
        int exit_code = window.RunMessageLoop();
        tray.Stop();
        return exit_code;
    }
    catch (const std::exception& e)
    {
        FOCA_LOG_CRITICAL("Unhandled exception: {}", e.what());
    }
    catch (...)
    {
        FOCA_LOG_CRITICAL("Unknown unhandled exception.");
    }

    return EXIT_FAILURE;
#endif
}
