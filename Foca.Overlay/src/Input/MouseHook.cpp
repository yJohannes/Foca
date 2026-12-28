#include "pch.h"
#include "MouseHook.h"

#include <winuser.h>

#include "InputEvent.h"
#include "Core/Log.h"


namespace Foca::Input
{
    MouseHook* MouseHook::instance_ = nullptr;

    void MouseHook::Start(Handler handler)
    {
        handler_ = handler;
        instance_ = this;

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

        if (instance_ == this)
        {
            instance_ = nullptr;
        }

        handler_ = nullptr;
    }


    LRESULT CALLBACK MouseHook::HookProc(
        int code,
        WPARAM wparam,
        LPARAM lparam)
    {
        if (instance_)
        {
            return instance_->HandleHookProc(
                code,
                wparam,
                lparam);
        }

        return ::CallNextHookEx(nullptr, code, wparam, lparam);
    }

    LRESULT CALLBACK MouseHook::HandleHookProc(
        int code,
        WPARAM wparam,
        LPARAM lparam)
    {
        if (code == HC_ACTION &&
            (wparam == WM_LBUTTONDOWN || wparam == WM_RBUTTONDOWN))
        {
            auto* info = reinterpret_cast<MSLLHOOKSTRUCT*>(lparam);

            HWND hwnd = ::WindowFromPoint(info->pt);
            hwnd = ::GetAncestor(hwnd, GA_ROOT);

            const auto type = wparam == WM_LBUTTONDOWN
                ? MouseEvent::Type::LeftClick
                : MouseEvent::Type::RightClick;

            if (handler_({ .type = type, .hwnd = hwnd, .point = info->pt }))
                return 1; // Consume click.
        }

        return ::CallNextHookEx(nullptr, code, wparam, lparam);
    }

}
