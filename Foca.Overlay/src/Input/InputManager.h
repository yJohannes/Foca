#pragma once

#include <Windows.h>
#include <thread>

#include "Windowing/WindowManager.h"


namespace Foca::Input
{
    struct MouseInputEvent
    {
        enum class Type
        {
            Select,
            Deselect
        };

        Type type;
        HWND hwnd;
    };

    class InputManager
    {
    public:
        void Initialize(Foca::Windowing::WindowManager& wm);

        static LRESULT CALLBACK MouseHookProc(
            int nCode,
            WPARAM wParam,
            LPARAM lParam);

        LRESULT HandleMouseInput(
            int nCode,
            WPARAM wParam,
            LPARAM lParam);

    private:
        static InputManager* s_Instance;
        std::thread m_HookThread;
        HHOOK m_MouseHook = nullptr;
    };
}

