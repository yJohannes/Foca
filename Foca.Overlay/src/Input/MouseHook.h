#pragma once

#include <functional>

#include <Windows.h>

#include "InputEvent.h"


namespace Foca::Input
{
    class MouseHook
    {
    public:
        /// @brief Return true to consume the click, false to let it through.
        using Handler = std::function<bool(const MouseEvent&)>;

        void Start(Handler handler);
        void Stop();

    private:
        static LRESULT CALLBACK HookProc(
            int nCode,
            WPARAM wParam,
            LPARAM lParam);

        LRESULT HandleHookProc(
            int nCode,
            WPARAM wParam,
            LPARAM lParam);

        // static instance pointer is unavoidable for LL hooks, but keep it
        // private to this one class
        static MouseHook* s_instance_;
        HHOOK mouse_hook_ = nullptr;
        Handler handler_;
    };
}

