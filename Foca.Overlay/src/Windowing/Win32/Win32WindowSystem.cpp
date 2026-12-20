#include "pch.h"
#include "Win32WindowSystem.h"

#include "Core/Log.h"
#include "Core/Assert.h"
#include "Core/Strings.h"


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
