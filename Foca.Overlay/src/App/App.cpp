#include "pch.h"
#include "App.h"
#include "resource.h" // IDI_FOCA

#include "Core/CrashDumps.h"
#include "Core/Log.h"
#include "Core/Paths.h"
#include "Settings/SettingsManager.h"
#include "GuiLauncher.h"
#include "TrayTexts.h"


namespace Foca
{
    namespace
    {
        Settings::AppSettings LoadSettings()
        {
            try
            {
                FOCA_LOG_INFO("Loading settings...");
                auto settings = Settings::SettingsManager::Load(Core::Paths::GetSettingsFile());
                FOCA_LOG_INFO("Loaded settings.");
                return settings;
            }
            catch (const std::exception& e)
            {
                FOCA_LOG_CRITICAL("{}", e.what());
                return {};
            }
        }
    }

    App::Bootstrap::Bootstrap()
    {
        Core::Log::Initialize(Core::Paths::GetLogFile());
        Core::CrashDumps::Install(Core::Paths::GetCrashDumpDirectory());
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
        if (!overlay_controller_.Start(hinstance_, LoadSettings()))
        {
            FOCA_LOG_CRITICAL("Failed to start the overlay.");
            return false;
        }

        if (!overlay_rpc_.Start())
        {
            FOCA_LOG_ERROR("Failed to start the pipe; continuing without a connection to the GUI.");
        }

        input_manager_.Start();
        SetupTray();

        return true;
    }

    void App::SetupTray()
    {
        // These run on the tray thread, each time the menu opens.
        const auto text = [this](std::wstring TrayTexts::* which)
        {
            return [this, which] { return GetTrayTexts(overlay_controller_.GetLanguage()).*which; };
        };

        const auto dimming_text = [this]
        {
            const auto texts = GetTrayTexts(overlay_controller_.GetLanguage());
            return overlay_controller_.IsEnabled() ? texts.turn_off : texts.turn_on;
        };

        tray_.SetIcon(::LoadIconW(hinstance_, MAKEINTRESOURCEW(IDI_FOCA)))
            .SetTooltip(L"Foca")
            .SetDefaultAction([this] { OpenSettings(); })
            .AddItem(dimming_text, [this] { overlay_controller_.RequestEnabled(!overlay_controller_.IsEnabled()); })
            .AddItem(text(&TrayTexts::settings), [this] { OpenSettings(); })
            .AddSeparator()
            .AddItem(text(&TrayTexts::quit), [this] { RequestQuit(); });

        if (!tray_.Start())
        {
            FOCA_LOG_WARN("Failed to start tray icon; continuing without it.");
        }
    }

    int App::RunMessageLoop()
    {
        MSG msg{};
        while (::GetMessageW(&msg, nullptr, 0, 0) > 0)
        {
            ::TranslateMessage(&msg);
            ::DispatchMessageW(&msg);
        }

        Shutdown();
        return static_cast<int>(msg.wParam);
    }

    void App::Shutdown()
    {
        if (shut_down_)
        {
            return;
        }
        shut_down_ = true;

        tray_.Stop();
        input_manager_.Stop();

        // The controller before the pipe: the pipe thread can be waiting for the overlay
        // window to answer a message, and destroying the window releases it.
        overlay_controller_.Stop();
        overlay_rpc_.Stop();
    }

    void App::OpenSettings()
    {
        Foca::LaunchGui();
    }

    void App::RequestQuit()
    {
        overlay_rpc_.NotifyQuit();
        ::PostThreadMessageW(main_thread_id_, WM_QUIT, 0, 0);
    }
}
