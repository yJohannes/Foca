#include "pch.h"
#include "Win32WindowSystem.h"

#include "Core/Log.h"
#include "Core/Assert.h"


namespace Foca::Windowing
{
    std::vector<HWND> Win32WindowSystem::GetTopLevelWindowsTopToBottom() const
    {
        std::vector<HWND> hwnds;

        for (
            HWND hwnd = ::GetTopWindow(nullptr);
            hwnd != nullptr;
            hwnd = ::GetWindow(hwnd, GW_HWNDNEXT))
        {
            hwnds.push_back(hwnd);
        }

        return hwnds;
    }

    bool Win32WindowSystem::PlaceWindowAfter(HWND hwnd, HWND insert_after_hwnd)
    {
        FOCA_ASSERT(hwnd != nullptr, "hwnd is nullptr.");
        FOCA_ASSERT(insert_after_hwnd != nullptr, "insert_after_hwnd is nullptr.");

        // Restore the window if it is minimized.
        // DON'T, because this makes minimizing impossible.
        // if (::IsIconic(hwnd))
        // {
        //     ::ShowWindow(hwnd, SW_RESTORE);
        // }

        BOOL succeeded = ::SetWindowPos(
            hwnd,
            insert_after_hwnd,
            0, 0, 0, 0,
            SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);

        if (!succeeded)
        {
            FOCA_LOG_ERROR(
                "SetWindowPos failed for HWND={:#x}, error={}",
                reinterpret_cast<std::uintptr_t>(hwnd),
                ::GetLastError());
        }

        return succeeded != FALSE;
    }

    void Win32WindowSystem::FocusWindow(HWND hwnd)
    {
        ::SetForegroundWindow(hwnd);
    }

    HMONITOR Win32WindowSystem::GetScreen(HWND hwnd) const
    {
        return ::MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
    }

    std::vector<RECT> Win32WindowSystem::GetScreenBounds() const
    {
        std::vector<RECT> bounds;

        ::EnumDisplayMonitors(
            nullptr,
            nullptr,
            [](HMONITOR, HDC, LPRECT rect, LPARAM result) -> BOOL
            {
                reinterpret_cast<std::vector<RECT>*>(result)->push_back(*rect);
                return TRUE;
            },
            reinterpret_cast<LPARAM>(&bounds));

        return bounds;
    }
}
