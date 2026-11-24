#include "pch.h"
#include "MouseHook.h"

#include <winuser.h>

#include "InputEvent.h"
#include "Core/Log.h"


namespace Foca::Input
{
    MouseHook* MouseHook::s_instance_ = nullptr;

    void MouseHook::Start(Handler handler)
    {
        handler_ = handler;
        s_instance_ = this;

        mouse_hook_ = ::SetWindowsHookExW(
            WH_MOUSE_LL,
            &MouseHook::HookProc,
            nullptr,
            0
        );

        if (!mouse_hook_)
        {
            FOCA_LOG_ERROR(
                "Failed to install mouse hook: {}",
                ::GetLastError()
            );
            return;
        }

        FOCA_LOG_DEBUG("Installed mouse hook succesfully.");
    }


    void MouseHook::Stop()
    {
        if (mouse_hook_)
        {
            if (!::UnhookWindowsHookEx(mouse_hook_))
            {
                FOCA_LOG_ERROR(
                    "Failed to remove mouse hook: {}",
                    ::GetLastError()
                );
            }
            else
            {
                FOCA_LOG_DEBUG("Removed mouse hook successfully.");
            }

            mouse_hook_ = nullptr;
        }

        if (s_instance_ == this)
        {
            s_instance_ = nullptr;
        }

        handler_ = nullptr;
    }


    LRESULT CALLBACK MouseHook::HookProc(
        int nCode,
        WPARAM wParam,
        LPARAM lParam)
    {
        if (s_instance_)
        {
            return s_instance_->HandleHookProc(
                nCode,
                wParam,
                lParam);
        }

        return ::CallNextHookEx(nullptr, nCode, wParam, lParam);
    }

    LRESULT CALLBACK MouseHook::HandleHookProc(
        int nCode,
        WPARAM wParam,
        LPARAM lParam)
    {
        if (nCode == HC_ACTION &&
            (wParam == WM_LBUTTONDOWN || wParam == WM_RBUTTONDOWN))
        {
            auto* info = reinterpret_cast<MSLLHOOKSTRUCT*>(lParam);

            HWND hwnd = ::WindowFromPoint(info->pt);
            hwnd = ::GetAncestor(hwnd, GA_ROOT);

            const auto type = wParam == WM_LBUTTONDOWN
                ? MouseEvent::Type::LeftClick
                : MouseEvent::Type::RightClick;

            if (handler_({ .type = type, .hwnd = hwnd }))
                return 1; // Consume click.
        }

        return ::CallNextHookEx(nullptr, nCode, wParam, lParam);
    }

}
