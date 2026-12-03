#include "pch.h"
#include "App.h"
#include "resource.h" // IDI_FOCA

#include "Core/Log.h"
#include "Core/Paths.h"

namespace Foca
{
    App::Bootstrap::Bootstrap()
    {
        Core::Log::Initialize(Core::Paths::GetLogFile());
        // Ensures GLFW doesn't break stuff
        ::SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    }

    App::Bootstrap::~Bootstrap()
    {
        // Runs after every other member has been destroyed, so anything that logs
        // from a destructor (InputManager, MouseHook::Stop, ...) is still safe.
        Core::Log::Shutdown();
    }

    App::App(HINSTANCE hinstance)
        : hinstance_(hinstance)
        , main_thread_id_(::GetCurrentThreadId())
        , instance_(Core::SingleInstanceType::Local, L"Foca.Overlay")
    {
    }

    App::~App()
    {
        Shutdown();
    }

    int App::Run()
    {
        if (instance_.AlreadyRunning())
        {
            FOCA_LOG_INFO("Another instance of Foca.Overlay is already running. Exiting.");
            return 0;
        }

        if (!Initialize())
        {
            return EXIT_FAILURE;
        }

#ifdef _DEBUG
        return RunMessageLoop();
#else
        try
        {
            return RunMessageLoop();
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

    bool App::Initialize()
    {
        if (!overlay_window_.Create(hinstance_))
        {
            FOCA_LOG_CRITICAL("Failed to create overlay window.");
            return false;
        }

        SetupTray();

#ifdef _DEBUG
        debug_window_manager_.Start();
#endif

        return true;
    }

    void App::SetupTray()
    {
        tray_.SetIcon(::LoadIconW(hinstance_, MAKEINTRESOURCEW(IDI_FOCA)))
            .SetTooltip(L"Foca")
            .SetDefaultAction([this] { OpenSettings(); })
            .AddItem(L"Settings", [this] { OpenSettings(); })
            .AddSeparator()
            .AddItem(L"Quit Foca", [this] { RequestQuit(); });

        if (!tray_.Start())
        {
            FOCA_LOG_WARN("Failed to start tray icon; continuing without it.");
        }
    }

    int App::RunMessageLoop()
    {
        const int exit_code = overlay_window_.RunMessageLoop();
        Shutdown();
        return exit_code;
    }

    void App::Shutdown()
    {
        if (shut_down_)
        {
            return;
        }
        shut_down_ = true;

#ifdef _DEBUG
        debug_window_manager_.Stop();   // signals + joins the GLFW thread
#endif
        tray_.Stop();
    }

    void App::OpenSettings()
    {
        // Option A: launch the GUI exe (unpackaged WinUI3)
        // ::ShellExecuteW(nullptr, L"open", L"C:\\Path\\To\\Foca.exe", L"--settings",
        //                 nullptr, SW_SHOWNORMAL);

        // Option B: custom protocol registered by the GUI (also works if packaged)
        // ::ShellExecuteW(nullptr, L"open", L"foca://settings", nullptr, nullptr, SW_SHOWNORMAL);
    }

    void App::RequestQuit()
    {
        quit_requested_ = true;
        ::PostThreadMessageW(main_thread_id_, WM_QUIT, 0, 0);
    }
}
