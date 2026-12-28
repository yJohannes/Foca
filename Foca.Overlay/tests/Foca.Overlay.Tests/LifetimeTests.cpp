#include "pch.h"

#include <gtest/gtest.h>

#include "Input/InputManager.h"
#include "Windowing/Tracking/WindowManager.h"


// A second overlay creates these and exits without starting them, which used to crash.
TEST(Lifetime, ObjectsThatWereNeverStartedCanBeStoppedAndDestroyed)
{
    Foca::Windowing::WindowManager window_manager;
    Foca::Input::InputManager input_manager(window_manager, [](HWND) { return true; });

    window_manager.Shutdown();
    window_manager.Shutdown();
}
