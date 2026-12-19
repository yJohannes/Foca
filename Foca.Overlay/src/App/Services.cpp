#include "pch.h"
#include "Services.h"

#include <memory>

#include "Core/Audio.h"
#include "Core/Log.h"
#include "Input/InputManager.h"
#include "Windowing/Tracking/WindowManager.h"

namespace Foca
{
    std::unique_ptr<Foca::Windowing::WindowManager> Services::s_windowManager = nullptr;
    std::unique_ptr<Foca::Input::InputManager> Services::s_inputManager = nullptr;
    std::unique_ptr<Foca::Audio> Services::s_audio = nullptr;


    void Services::Initialize(HWND overlayHwnd)
    {
        FOCA_LOG_INFO("Initializing services...");

        s_windowManager = std::make_unique<Foca::Windowing::WindowManager>();
        s_inputManager = std::make_unique<Foca::Input::InputManager>();
        s_audio = std::make_unique<Foca::Audio>();

        s_windowManager->Initialize(overlayHwnd);

        if (!s_audio->Initialize())
        {
            FOCA_LOG_ERROR("Failed to initialize audio.");
        }

        FOCA_LOG_INFO("Initialized services.");
    }

    void Services::Shutdown()
    {
        // The services are null if Initialize() never ran: a second instance exits
        // before creating the window, and Create() can fail.
        if (s_windowManager)
        {
            // Its thread calls back into Services::WindowManager(), which is already
            // null while reset() runs the destructor. So stop the thread first.
            s_windowManager->Shutdown();
        }

        if (s_audio)
        {
            s_audio->Shutdown();
        }

        s_inputManager.reset();
        s_audio.reset();
        s_windowManager.reset();
    }

    Foca::Audio& Services::Audio()
    {
        return *s_audio;
    }

    Foca::Windowing::WindowManager& Services::WindowManager()
    {
        return *s_windowManager;
    }

    Foca::Input::InputManager& Services::InputManager()
    {
        return *s_inputManager;
    }
}
