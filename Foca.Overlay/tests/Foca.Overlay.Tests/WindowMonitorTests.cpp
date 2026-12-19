#include "pch.h"

#include <gtest/gtest.h>

#include "Windowing/Tracking/WindowMonitor.h"

using namespace Foca::Windowing;


// The overlay is usually launched from the GUI, which then already has the focus.
TEST(WindowMonitor, KnowsTheWindowThatWasFocusedBeforeItStarted)
{
    const HWND focused = ::GetForegroundWindow();

    if (!focused)
        GTEST_SKIP() << "No window has the focus.";

    std::vector<HWND> reported;

    WindowMonitor monitor(WindowFilter([focused](HWND hwnd) { return hwnd == focused; }));
    monitor.Initialize({
        .on_window_foreground = [&](const WindowInfo& window) { reported.push_back(window.hwnd); } });
    monitor.Start();
    const HWND reported_focus = monitor.GetFocusedWindow();
    monitor.Stop();

    if (::GetForegroundWindow() != focused)
        GTEST_SKIP() << "The focus changed during the test.";

    EXPECT_EQ(reported_focus, focused);
    EXPECT_EQ(reported, std::vector<HWND>{ focused });
}
