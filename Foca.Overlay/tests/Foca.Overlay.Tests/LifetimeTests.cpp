#include "pch.h"

#include <gtest/gtest.h>

#include "Core/Audio.h"
#include "Input/InputManager.h"
#include "Windowing/Tracking/WindowManager.h"


// A second overlay creates these and exits without starting them, which used to crash.
TEST(Lifetime, ObjectsThatWereNeverStartedCanBeStoppedAndDestroyed)
{
    Foca::Audio audio;
    Foca::Windowing::WindowManager window_manager;
    Foca::Input::InputManager input_manager(window_manager, audio);

    window_manager.Shutdown();
    window_manager.Shutdown();
    audio.Shutdown();
}
