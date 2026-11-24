#pragma once

#include <Windows.h>

#include "InputEvent.h"
#include "MouseHook.h"


namespace Foca::Input
{
    class InputManager
    {
    public:
        InputManager();
        ~InputManager();

        bool HandleMouseInput(const MouseEvent& event);

    private:
        MouseHook mouse_hook_;
    };
}

