#include "pch.h"

#include "Core/Log.h"
#include "Core/Paths.h"
#include "Core/SingleInstance.h"
#include "IPC/NamedPipeServer.h"
#include "Overlay/OverlayWindow.h"
#include "Windowing/WindowMonitor.h"


int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, LPWSTR, int)
{
    Foca::Core::Log::Initialize(Foca::Core::Paths::GetLogFile());

    auto instance = Foca::Core::SingleInstance(
        Foca::Core::SingleInstanceType::Local,
        L"Foca.Overlay");

    if (instance.AlreadyRunning())
    {
		FOCA_LOG_INFO("Another instance of Foca.Overlay is already running. Exiting.");
        return 0;
    }

    auto window = Foca::Overlay::OverlayWindow();

    if (!window.Create(hInstance))
    {
        FOCA_LOG_CRITICAL("Failed to create overlay window.");
        return EXIT_FAILURE;
    }

    auto pipeServer = Foca::IPC::NamedPipeServer(
        L"Foca",
        [&window](const std::string& message)
        { return window.HandlePipeMessage(message); });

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