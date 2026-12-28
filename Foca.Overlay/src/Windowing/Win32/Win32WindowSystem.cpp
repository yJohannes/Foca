#include "pch.h"
#include "Win32WindowSystem.h"

#include <dwmapi.h>

#include "Core/Log.h"
#include "Core/Assert.h"
#include "Core/Strings.h"
#include "Windowing/Model/WindowInfo.h"


namespace Foca::Windowing
{
    namespace
    {
        /// @param device_name Such as "DISPLAY1". Windows can give it to another screen later, so
        /// it is only the id of a screen that has no better one, as in some virtual machines.
        std::string GetScreenId(const wchar_t* device_name)
        {
            DISPLAY_DEVICEW screen{ .cb = sizeof(screen) };

            for (DWORD i = 0; ::EnumDisplayDevicesW(device_name, i, &screen, EDD_GET_DEVICE_INTERFACE_NAME); ++i)
            {
                if ((screen.StateFlags & DISPLAY_DEVICE_ACTIVE) && screen.DeviceID[0] != L'\0')
                    return Core::Strings::WideToUtf8(screen.DeviceID);
            }

            return Core::Strings::WideToUtf8(device_name);
        }

        bool SetZOrder(HWND hwnd, HWND insert_after_hwnd)
        {
            return ::SetWindowPos(
                hwnd,
                insert_after_hwnd,
                0, 0, 0, 0,
                SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE) != FALSE;
        }

        /// Windows doesn't let a normal program name the window of a program that runs as
        /// administrator as the one to go below. So go below the next window under it, and
        /// then move that window back up above hwnd.
        bool PlaceBelowAdminWindow(HWND hwnd, HWND admin_hwnd)
        {
            for (HWND below = ::GetWindow(admin_hwnd, GW_HWNDNEXT); ; below = ::GetWindow(below, GW_HWNDNEXT))
            {
                if (below == hwnd)
                    return true;

                if (!below)
                    return SetZOrder(hwnd, HWND_BOTTOM);

                // Hidden windows between them don't matter, and other admin windows can't be named either.
                if (!::IsWindowVisible(below) || RunsAsAdministrator(below))
                    continue;

                return SetZOrder(hwnd, below) && SetZOrder(below, hwnd);
            }
        }
    }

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

        if (SetZOrder(hwnd, insert_after_hwnd))
            return true;

        const DWORD error = ::GetLastError();

        // Expected with programs that run as administrator, such as Device Manager. Their own
        // windows can't be moved, but other windows can go below them in another way.
        if (error == ERROR_ACCESS_DENIED)
        {
            const bool placed = !RunsAsAdministrator(hwnd) && PlaceBelowAdminWindow(hwnd, insert_after_hwnd);

            FOCA_LOG_DEBUG(
                "Access denied placing HWND={:#x} after HWND={:#x}. Placed another way: {}",
                reinterpret_cast<std::uintptr_t>(hwnd),
                reinterpret_cast<std::uintptr_t>(insert_after_hwnd),
                placed);

            return placed;
        }

        FOCA_LOG_ERROR(
            "SetWindowPos failed for HWND={:#x}, error={}",
            reinterpret_cast<std::uintptr_t>(hwnd),
            error);

        return false;
    }

    void Win32WindowSystem::FocusWindow(HWND hwnd)
    {
        ::SetForegroundWindow(hwnd);
    }

    HWND Win32WindowSystem::GetWindowBelow(HWND hwnd, POINT point) const
    {
        for (HWND below = ::GetWindow(hwnd, GW_HWNDNEXT); below; below = ::GetWindow(below, GW_HWNDNEXT))
        {
            RECT bounds{};

            if (!::IsWindowVisible(below) || !::GetWindowRect(below, &bounds) || !::PtInRect(&bounds, point))
                continue;

            // Clicks go through it, as with the overlays of other programs.
            if (::GetWindowLongPtrW(below, GWL_EXSTYLE) & WS_EX_TRANSPARENT)
                continue;

            // For example on another virtual desktop.
            DWORD cloaked = 0;
            ::DwmGetWindowAttribute(below, DWMWA_CLOAKED, &cloaked, sizeof(cloaked));

            if (!cloaked)
                return below;
        }

        return nullptr;
    }

    HMONITOR Win32WindowSystem::GetScreen(HWND hwnd) const
    {
        return ::MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
    }

    std::vector<Screen> Win32WindowSystem::GetScreens() const
    {
        std::vector<Screen> screens;

        ::EnumDisplayMonitors(
            nullptr,
            nullptr,
            [](HMONITOR monitor, HDC, LPRECT, LPARAM result) -> BOOL
            {
                MONITORINFOEXW info{};
                info.cbSize = sizeof(info);

                // Fails if the screen was disconnected just now.
                if (::GetMonitorInfoW(monitor, &info))
                {
                    reinterpret_cast<std::vector<Screen>*>(result)->push_back(
                        { GetScreenId(info.szDevice), info.rcMonitor });
                }

                return TRUE;
            },
            reinterpret_cast<LPARAM>(&screens));

        return screens;
    }
}
