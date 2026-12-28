#pragma once

#include <cstdint>

#include <Windows.h>


namespace Foca::Input
{
    enum class HotkeyAction { Quit, ToggleOverlay };

    struct HotkeyEvent { HotkeyAction action; };

    struct MouseEvent
    {
        enum class Type : uint8_t
        {
            LeftClick,
            RightClick
        };

        Type type;
        HWND hwnd;
        POINT point{}; // on the desktop
    };
}
