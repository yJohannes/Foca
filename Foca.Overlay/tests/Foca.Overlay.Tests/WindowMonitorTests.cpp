#include "pch.h"

#include <atomic>

#include <gtest/gtest.h>

#include "Windowing/Tracking/WindowMonitor.h"
#include "Windowing/Win32/Win32EventSource.h"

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

// Switching to another virtual desktop cloaks the windows of the old one. Nothing must be dimmed
// on the new desktop when its last window closes.
TEST(WindowMonitor, ACloakedWindowIsNotOpen)
{
    const HWND window = ::CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"Static", L"Foca test", WS_POPUP,
        0, 0, 10, 10, nullptr, nullptr, nullptr, nullptr);
    ASSERT_TRUE(window);
    ::ShowWindow(window, SW_SHOWNOACTIVATE);

    std::atomic<int> cloaked = 0;
    std::atomic<int> uncloaked = 0;

    WindowMonitor monitor(WindowFilter([window](HWND hwnd) { return hwnd == window; }));
    monitor.Initialize({
        .on_window_cloaked = [&](HWND, bool is_cloaked) { ++(is_cloaked ? cloaked : uncloaked); } });
    monitor.Start();
    EXPECT_TRUE(monitor.HasOpenWindow());

    // Only the events: the window stays where it is, so the test doesn't disturb the desktop.
    const auto notify = [window](DWORD event)
        {
            ::NotifyWinEvent(event, window, OBJID_WINDOW, CHILDID_SELF);
        };

    // The hooks are installed on another thread, so repeat until the first event arrives.
    for (int i = 0; i < 200 && cloaked == 0; ++i)
    {
        notify(EVENT_OBJECT_CLOAKED);
        ::Sleep(10);
    }

    ::Sleep(50);
    EXPECT_GT(cloaked, 0);
    EXPECT_FALSE(monitor.HasOpenWindow());
    EXPECT_TRUE(monitor.IsTrackedWindow(window)) << "It keeps its layer.";

    const int uncloaked_before = uncloaked;
    notify(EVENT_OBJECT_UNCLOAKED);

    // Uncloaking tracks the window again, which asks this thread for its title. Answer it,
    // or stopping the monitor would wait forever.
    const auto answer_messages = [](int ms)
        {
            for (int i = 0; i < ms / 10; ++i)
            {
                MSG msg{};
                while (::PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
                    ::DispatchMessageW(&msg);

                ::Sleep(10);
            }
        };

    for (int i = 0; i < 200 && uncloaked == uncloaked_before; ++i)
        answer_messages(10);

    EXPECT_GT(uncloaked, uncloaked_before);
    EXPECT_TRUE(monitor.HasOpenWindow());

    answer_messages(100);
    monitor.Stop();
    ::DestroyWindow(window);
}

// Dragging a window to another screen changes what is dimmed there.
TEST(WindowMonitor, ReportsWhenTheUserLetsGoOfAWindow)
{
    const HWND window = ::CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"Static", L"Foca test", WS_POPUP,
        0, 0, 10, 10, nullptr, nullptr, nullptr, nullptr);
    ASSERT_TRUE(window);

    std::atomic<int> moved = 0;

    WindowMonitor monitor(WindowFilter([window](HWND hwnd) { return hwnd == window; }));
    monitor.Initialize({ .on_window_moved = [&](HWND hwnd) { moved += hwnd == window; } });
    monitor.Start();

    // The hooks are installed on another thread, so repeat until the first event arrives.
    for (int i = 0; i < 200 && moved == 0; ++i)
    {
        ::NotifyWinEvent(EVENT_SYSTEM_MOVESIZEEND, window, OBJID_WINDOW, CHILDID_SELF);
        ::Sleep(10);
    }

    EXPECT_GT(moved, 0);

    monitor.Stop();
    ::DestroyWindow(window);
}

// The thread sleeps until Windows wakes it, so an event must be a reason to wake up.
TEST(WinEventSource, AnEventWakesTheSleepingThread)
{
    const HWND window = ::CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"Static", L"Foca test", WS_POPUP,
        0, 0, 10, 10, nullptr, nullptr, nullptr, nullptr);
    ASSERT_TRUE(window);

    std::atomic<int> shown = 0;

    WinEventSource source;
    source.Start([&](const WinEventSource::Event& event)
    {
        if (event.hwnd == window && event.kind == WinEventSource::EventKind::WindowShown)
            ++shown;
    });

    ::Sleep(300); // Time to install the hooks and fall asleep.
    ::ShowWindow(window, SW_SHOWNOACTIVATE);

    for (int i = 0; i < 200 && shown == 0; ++i)
        ::Sleep(10);

    EXPECT_EQ(shown, 1);

    source.Stop(); // Never returns if this doesn't wake the thread.
    ::DestroyWindow(window);
}
