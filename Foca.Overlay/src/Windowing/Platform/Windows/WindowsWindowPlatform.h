#pragma once

#include "pch.h"

#include <unordered_map>

#include "Core/Types.h"
#include "Platform/WindowPlatform.h"
#include "Platform/Windows/WindowsWindowPlatform.h"


namespace Foca::Windowing::Platform
{
    class WindowsWindowPlatform : public WindowPlatform
    {
    public:
        ~WindowsWindowPlatform() = default;

        void SetZOrder(
            WindowId window,
            std::optional<WindowId> insertAfter) override
        {
            HWND hWnd = m_idToHwnd.at(window);

            HWND after = insertAfter
                ? m_idToHwnd.at(*insertAfter)
                : HWND_TOP;

            ::SetWindowPos(
                hWnd,
                after,
                0, 0, 0, 0,
                SWP_NOMOVE | SWP_NOSIZE);
        }

    private:
        std::unordered_map<WindowId, HWND> m_idToHwnd;

        void CALLBACK WinEventProc(
            HWINEVENTHOOK hook,
            DWORD event,
            HWND hWnd,
            LONG idObject,
            LONG idChild,
            DWORD eventThread,
            DWORD eventTime
        );
    };
}