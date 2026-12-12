#pragma once

#include <Windows.h>

#include <memory>

#include "Input/InputManager.h"
#include "Windowing/Tracking/WindowManager.h"
#include "Audio/Audio.h"

namespace Foca
{
    class Services
    {
    public:
        static Foca::Audio& Audio();
        static Foca::Windowing::WindowManager& WindowManager();
        static Foca::Input::InputManager& InputManager();

        static void Initialize(HWND overlayHwnd);
        static void Shutdown();

    private:
        static std::unique_ptr<Foca::Audio> s_audio;
        static std::unique_ptr<Foca::Windowing::WindowManager> s_windowManager;
        static std::unique_ptr<Foca::Input::InputManager> s_inputManager;
    };

} // namespace Foca
