#pragma once

#include <string>
#include <vector>

#include <Windows.h>


namespace Foca::Windowing
{
    struct Screen
    {
        /// The same each time the screen is connected. The GUI's Screens.cs must find the same id.
        std::string id;

        /// Including the taskbar.
        RECT bounds{};
    };

    /*
     * Everything WindowManager needs from the OS window system.
     *
     * A fake implementation lets the manager be tested without a desktop.
     */
    class IWindowSystem
    {
    public:
        virtual ~IWindowSystem() = default;

        /// @brief All top-level windows, topmost first. Not filtered.
        virtual std::vector<HWND> GetTopLevelWindowsTopToBottom() const = 0;

        /// @brief Places hwnd directly below insert_after_hwnd in the Z-order,
        /// without moving, resizing or activating it.
        ///
        /// @return false if the OS call failed.
        virtual bool PlaceWindowAfter(HWND hwnd, HWND insert_after_hwnd) = 0;

        virtual void FocusWindow(HWND hwnd) = 0;

        /// @brief The first window below `hwnd` that the user can see at this point of the desktop,
        /// or nullptr.
        virtual HWND GetWindowBelow(HWND hwnd, POINT point) const = 0;

        /// @brief The screen that most of the window is on. For a minimized window, the screen
        /// it will be restored to.
        virtual HMONITOR GetScreen(HWND hwnd) const = 0;

        virtual std::vector<Screen> GetScreens() const = 0;
    };
}
