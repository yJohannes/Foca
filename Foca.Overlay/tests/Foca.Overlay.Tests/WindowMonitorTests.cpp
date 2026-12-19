#include "pch.h"

#include <atomic>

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

TEST(WindowMonitor, ReportsMinimizingAndRestoring)
{
    // A tool window without activation, so the test doesn't disturb the desktop.
    const HWND window = ::CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"Static", L"Foca test", WS_POPUP | WS_MINIMIZEBOX,
        0, 0, 10, 10, nullptr, nullptr, nullptr, nullptr);
    ASSERT_TRUE(window);
    ::ShowWindow(window, SW_SHOWNOACTIVATE);

    std::atomic<int> minimized = 0;
    std::atomic<int> restored = 0;

    WindowMonitor monitor(WindowFilter([window](HWND hwnd) { return hwnd == window; }));
    monitor.Initialize({
        .on_window_minimized = [&](HWND, bool is_minimized) { ++(is_minimized ? minimized : restored); } });
    monitor.Start();
    EXPECT_TRUE(monitor.HasOpenWindow());

    // The hooks are installed on another thread, so repeat until the first event arrives.
    for (int i = 0; i < 200 && minimized == 0; ++i)
    {
        ::ShowWindow(window, SW_SHOWNOACTIVATE);
        ::ShowWindow(window, SW_SHOWMINNOACTIVE);
        ::Sleep(10);
    }

    ::Sleep(50);
    EXPECT_GT(minimized, 0);
    EXPECT_FALSE(monitor.HasOpenWindow());

    const int restored_before = restored;
    ::ShowWindow(window, SW_SHOWNOACTIVATE);

    for (int i = 0; i < 200 && restored == restored_before; ++i)
        ::Sleep(10);

    EXPECT_GT(restored, restored_before);
    EXPECT_TRUE(monitor.HasOpenWindow());

    monitor.Stop();
    ::DestroyWindow(window);
}
