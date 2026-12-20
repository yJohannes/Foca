#include "pch.h"

#include <gtest/gtest.h>

#include "Overlay/Fade.h"
#include "Overlay/OverlayWindow.h"

using Foca::Overlay::Fade;
using Foca::Overlay::OverlayWindow;

namespace
{
    BYTE GetAlpha(HWND hwnd)
    {
        BYTE alpha = 0;
        ::GetLayeredWindowAttributes(hwnd, nullptr, &alpha, nullptr);
        return alpha;
    }

    /// Runs the message loop until the condition is true, for at most two seconds.
    template<typename Condition>
    bool RunUntil(Condition condition)
    {
        for (const auto end = ::GetTickCount64() + 2000; ::GetTickCount64() < end; ::Sleep(1))
        {
            MSG msg;
            while (::PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
                ::DispatchMessageW(&msg);

            if (condition())
                return true;
        }

        return false;
    }
}


TEST(Fade, GoesFromHiddenToVisibleAndBack)
{
    const auto start = Fade::Clock::now();
    Fade fade;
    EXPECT_EQ(fade.GetLevel(start), 0.0);
    EXPECT_TRUE(fade.HasEnded(start));

    fade.Start(true, start);
    EXPECT_EQ(fade.GetLevel(start), 0.0);
    EXPECT_FALSE(fade.HasEnded(start));
    EXPECT_NEAR(fade.GetLevel(start + Fade::duration / 2), 0.5, 0.01);
    EXPECT_TRUE(fade.HasEnded(start + Fade::duration));

    const auto later = start + std::chrono::hours(1);
    EXPECT_EQ(fade.GetLevel(later), 1.0);

    fade.Start(false, later);
    EXPECT_NEAR(fade.GetLevel(later + Fade::duration / 2), 0.5, 0.01);
    EXPECT_EQ(fade.GetLevel(later + Fade::duration), 0.0);
}

TEST(Fade, TurningAroundHalfwayDoesNotJump)
{
    const auto start = Fade::Clock::now();
    const auto halfway = start + Fade::duration / 2;

    Fade fade;
    fade.Start(true, start);
    fade.Start(false, halfway);

    EXPECT_NEAR(fade.GetLevel(halfway), 0.5, 0.01);
    EXPECT_TRUE(fade.HasEnded(halfway + Fade::duration * 6 / 10)) << "There is only half of the way to go.";
}

class OverlayFade : public testing::Test
{
protected:
    void SetUp() override
    {
        // To the left of every screen, so the test doesn't disturb the desktop.
        ASSERT_TRUE(overlay.Create(::GetModuleHandleW(nullptr), { -30000, 0, -29900, 100 }, nullptr));
        hwnd = overlay.Handle();

        settings.overlay_opacity = 40;
        overlay.SetAppearance(settings);
    }

    Foca::Settings::OverlaySettings settings;
    OverlayWindow overlay;
    HWND hwnd = nullptr;
};

TEST_F(OverlayFade, ChangesAtOnceWithoutAnimations)
{
    overlay.SetVisible(true, false);
    EXPECT_TRUE(::IsWindowVisible(hwnd));
    EXPECT_EQ(GetAlpha(hwnd), 102);

    overlay.SetVisible(false, false);
    EXPECT_FALSE(::IsWindowVisible(hwnd));
}

TEST_F(OverlayFade, FadesToItsOpacityAndHides)
{
    overlay.SetVisible(true, true);
    EXPECT_TRUE(::IsWindowVisible(hwnd));

    EXPECT_LT(GetAlpha(hwnd), 102) << "It must not start at its full opacity.";

    EXPECT_TRUE(RunUntil([&] { return GetAlpha(hwnd) == 102; }));

    settings.overlay_opacity = 100;
    overlay.SetAppearance(settings);
    EXPECT_EQ(GetAlpha(hwnd), 255) << "Moving the slider must not fade.";

    overlay.SetVisible(false, true);

    EXPECT_TRUE(::IsWindowVisible(hwnd)) << "It is still fading out.";

    EXPECT_TRUE(RunUntil([&] { return !::IsWindowVisible(hwnd); }));

    overlay.SetVisible(true, true);
    overlay.SetVisible(false, true);
    overlay.SetVisible(true, true);
    EXPECT_TRUE(RunUntil([&] { return GetAlpha(hwnd) == 255; }));
    EXPECT_TRUE(::IsWindowVisible(hwnd)) << "An older fade must not hide it.";
}
