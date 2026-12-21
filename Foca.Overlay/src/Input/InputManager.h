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
        /// @param last_used The last used window on the screen of the click.
        /// @return false if the click changed nothing, so the window should get it.
        bool HandleLayerClick(const MouseEvent& event, HWND last_used);

        void OnWindowFocused(HWND hwnd);

        Windowing::WindowManager& window_manager_;
        MouseHook mouse_hook_;
    };
}

