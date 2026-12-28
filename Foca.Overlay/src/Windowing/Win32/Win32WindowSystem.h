#pragma once

#include "Windowing/IWindowSystem.h"


namespace Foca::Windowing
{
    /// @brief The real implementation, backed by user32.
    class Win32WindowSystem final : public IWindowSystem
    {
    public:
        std::vector<HWND> GetTopLevelWindowsTopToBottom() const override;
        bool PlaceWindowAfter(HWND hwnd, HWND insert_after_hwnd) override;
        void FocusWindow(HWND hwnd) override;
        HWND GetWindowBelow(HWND hwnd, POINT point) const override;
        HMONITOR GetScreen(HWND hwnd) const override;
        std::vector<Screen> GetScreens() const override;
    };
}
