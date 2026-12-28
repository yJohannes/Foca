#include "pch.h"

#include <gtest/gtest.h>

#include "Input/InputManager.h"

using namespace Foca::Input;

namespace
{
    const HWND in_use = reinterpret_cast<HWND>(std::intptr_t{ 1 });
    const HWND other = reinterpret_cast<HWND>(std::intptr_t{ 2 });

    constexpr auto left = MouseEvent::Type::LeftClick;
    constexpr auto right = MouseEvent::Type::RightClick;

    // The window in use is in layer 0.
    ClickAction Click(
        MouseEvent::Type type,
        HWND hwnd,
        std::optional<Foca::Windowing::LayerId> clicked_layer,
        bool dimming_on = true)
    {
        return DecideClick({ type, hwnd }, { dimming_on, in_use, 0, clicked_layer });
    }
}


TEST(CtrlShiftClick, ChangesTheLayersOfOtherWindows)
{
    EXPECT_EQ(Click(left, other, 1), ClickAction::Add);
    EXPECT_EQ(Click(left, other, 0), ClickAction::TakeOut);
    EXPECT_EQ(Click(right, other, 0), ClickAction::Split);
    EXPECT_EQ(Click(right, other, 1), ClickAction::Split);
}

TEST(CtrlShiftClick, InTheWindowInUseIsForTheProgram)
{
    EXPECT_EQ(Click(left, in_use, 0), ClickAction::PassOn);
    EXPECT_EQ(Click(right, in_use, 0), ClickAction::PassOn);
}

TEST(CtrlShiftClick, IsForTheProgramWhileTheDimmingIsOff)
{
    for (const auto type : { left, right })
    {
        EXPECT_EQ(Click(type, other, 0, false), ClickAction::PassOn);
        EXPECT_EQ(Click(type, other, 1, false), ClickAction::PassOn);
    }
}

TEST(CtrlShiftClick, IsPassedOnWithoutALayer)
{
    EXPECT_EQ(Click(left, other, std::nullopt), ClickAction::PassOn) << "Such as the taskbar.";
    EXPECT_EQ(DecideClick({ left, other }, { true, nullptr, std::nullopt, 1 }), ClickAction::PassOn) << "Nothing is in use.";
}
