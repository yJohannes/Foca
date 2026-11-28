#include "pch.h"

#include "Services.h"

#include "pch.h"
#include <memory>

#include "Core/Log.h"
#include "Input/InputManager.h"
#include "Windowing/WindowManager.h"
#include "Audio.h"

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
        s_audio->Shutdown();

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
