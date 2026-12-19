#pragma once

#include <string>

#include <Windows.h>


namespace Foca::Windowing
{
    struct WindowInfo
    {
        HWND hwnd = nullptr;
        DWORD process_id = 0;
        bool minimized = false;

        std::wstring title;
        std::wstring class_name;
        std::wstring executable_path;
    };

    /// @brief Queries the OS for the current details of a window.
    WindowInfo QueryWindowInfo(HWND hwnd);

    void LogWindowInfo(const WindowInfo& window_info);
}
