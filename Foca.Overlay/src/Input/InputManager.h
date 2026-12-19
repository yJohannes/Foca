#pragma once

#include <Windows.h>

#include "InputEvent.h"
#include "MouseHook.h"


namespace Foca
{
    class Audio;
}

namespace Foca::Windowing
{
    class WindowManager;
}

namespace Foca::Input
{
    class InputManager
    {
    public:
        /// The window manager and the audio must outlive this object.
        InputManager(Windowing::WindowManager& window_manager, Audio& audio);
        ~InputManager();

        InputManager(const InputManager&) = delete;
        InputManager& operator=(const InputManager&) = delete;

        /// Starts listening to mouse clicks. The calling thread must run a message loop.
        void Start();
        void Stop();

        bool HandleMouseInput(const MouseEvent& event);

    private:
        Windowing::WindowManager& window_manager_;
        Audio& audio_;
        MouseHook mouse_hook_;
    };
}

