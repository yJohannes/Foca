#include "pch.h"

#include "Core/Log.h"
#include "Core/Paths.h"
#include "Core/SingleInstance.h"
#include "IPC/NamedPipeServer.h"
#include "Overlay/OverlayWindow.h"

#ifdef _DEBUG
#include <thread>

#include "DebugGUI/platform/window.h"
#include "DebugGUI/app/application.h"

#endif // _DEBUG

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, LPWSTR, int)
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

    if (!window.Create(hInstance))
    {
        FOCA_LOG_CRITICAL("Failed to create overlay window.");
        return EXIT_FAILURE;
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

    Foca::IPC::NamedPipeServer pipeServer
    {
        L"Foca",
        [&window](const std::string& message)
        { return window.HandlePipeMessage(message); }
    };

    pipeServer.Start();

#ifdef _DEBUG
    return window.RunMessageLoop();
#else
    try
    {
        return window.RunMessageLoop();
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
