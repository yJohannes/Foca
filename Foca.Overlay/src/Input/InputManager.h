#pragma once

#include <Windows.h>

#include "InputEvent.h"
#include "MouseHook.h"


namespace Foca::Windowing
{
    class WindowManager;
}

namespace Foca::Input
{
    class InputManager
    {
    public:
        /// The window manager must outlive this object.
        explicit InputManager(Windowing::WindowManager& window_manager);
        ~InputManager();

        InputManager(const InputManager&) = delete;
        InputManager& operator=(const InputManager&) = delete;

        /// Starts listening to mouse clicks. The calling thread must run a message loop.
        void Start();
        void Stop();

        bool HandleMouseInput(const MouseEvent& event);

    private:
        Windowing::WindowManager& window_manager_;
        MouseHook mouse_hook_;
    };
}

