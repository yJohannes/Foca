#include "pch.h"
#include "WindowMonitor.h"

#include "Windowing/Policy/WindowFilter.h"


namespace Foca::Windowing
{
    WindowMonitor::WindowMonitor(WindowFilter filter)
        : filter_(std::move(filter))
    {
    }

    WindowMonitor::~WindowMonitor()
    {
        Stop();
    }

    void WindowMonitor::Initialize(Callbacks callbacks)
    {
        window_added_callback_ = std::move(callbacks.on_window_added);
        window_removed_callback_ = std::move(callbacks.on_window_removed);
        window_foreground_callback_ = std::move(callbacks.on_window_foreground);
        window_minimized_callback_ = std::move(callbacks.on_window_minimized);
        window_moved_callback_ = std::move(callbacks.on_window_moved);
        z_order_changed_callback_ = std::move(callbacks.on_z_order_changed);
    }

    void WindowMonitor::TrackAllExistingWindows()
    {
        ::EnumWindows(
            [](HWND hwnd, LPARAM monitor_param) -> BOOL
            {
                auto* monitor =
                    reinterpret_cast<WindowMonitor*>(monitor_param);

                monitor->TrackWindow(hwnd);

                return TRUE;
            },
            reinterpret_cast<LPARAM>(this)
        );
    }

    void WindowMonitor::Start()
    {
        if (event_source_.IsRunning())
            return;

        // Synchronous initial state.
        TrackAllExistingWindows();

        // The focused window got its focus before we were listening, so no event will report it.
        HandleForegroundChange(::GetForegroundWindow());

        // Asynchronous monitoring.
        event_source_.Start(
            [this](const WinEventSource::Event& event)
            {
                HandleSourceEvent(event);
            });
    }

    void WindowMonitor::Stop()
    {
        if (!event_source_.IsRunning())
            return;

        event_source_.Stop();

        /*
         * The source thread has finished processing all events and
         * has already unhooked its WinEvent hooks.
         */
        {
            std::lock_guard lock(mutex_);

            registry_.ClearFocus();
        }
    }

    bool WindowMonitor::IsTrackedWindow(HWND hwnd) const
    {
        std::lock_guard lock(mutex_);

        return registry_.IsTracked(hwnd);
    }

    bool WindowMonitor::IsOpenWindow(HWND hwnd) const
    {
        std::lock_guard lock(mutex_);

        return registry_.IsOpen(hwnd);
    }

    bool WindowMonitor::HasOpenWindow() const
    {
        std::lock_guard lock(mutex_);

        return registry_.HasOpenWindow();
    }

    std::vector<WindowMonitor::WindowInfo> WindowMonitor::GetTrackedWindows() const
    {
        std::lock_guard lock(mutex_);

        return registry_.GetWindows();
    }

    std::unordered_map<HWND, WindowMonitor::WindowInfo> WindowMonitor::GetTrackedWindowsMap() const
    {
        std::lock_guard lock(mutex_);

        return registry_.GetWindowsMap();
    }

    HWND WindowMonitor::GetFocusedWindow() const
    {
        std::lock_guard lock(mutex_);

        return registry_.GetFocused();
    }

    std::deque<HWND> WindowMonitor::GetFocusHistory() const
    {
        std::lock_guard lock(mutex_);

        return registry_.GetFocusHistory();
    }

    std::vector<HWND> WindowMonitor::GetUsedWindows() const
    {
        std::lock_guard lock(mutex_);

        return registry_.GetUsedWindows();
    }

    void WindowMonitor::HandleSourceEvent(const WinEventSource::Event& event)
    {
        switch (event.kind)
        {
        case WinEventSource::EventKind::WindowShown:
            TrackWindow(event.hwnd);
            break;

        case WinEventSource::EventKind::WindowHidden:
        case WinEventSource::EventKind::WindowDestroyed:
            UntrackWindow(event.hwnd);
            break;

        case WinEventSource::EventKind::ForegroundChanged:
            HandleForegroundChange(event.hwnd);
            break;

        case WinEventSource::EventKind::MinimizeStarted:
            HandleMinimizeChange(event.hwnd, true);
            break;

        case WinEventSource::EventKind::MinimizeEnded:
            HandleMinimizeChange(event.hwnd, false);
            break;

        case WinEventSource::EventKind::WindowUncloaked:
            // A Store app, such as Calculator, opens cloaked and already has the focus then, so
            // the filter turned it down. No foreground event follows when it appears.
            if (::GetForegroundWindow() == event.hwnd)
                HandleForegroundChange(event.hwnd);
            else
                TrackWindow(event.hwnd);
            break;

        case WinEventSource::EventKind::ZOrderChanged:
            if (z_order_changed_callback_)
                z_order_changed_callback_();
            break;

        case WinEventSource::EventKind::MoveEnded:
            if (IsTrackedWindow(event.hwnd) && window_moved_callback_)
                window_moved_callback_(event.hwnd);
            break;
        }
    }

    void WindowMonitor::HandleMinimizeChange(HWND hwnd, bool minimized)
    {
        // The event is used instead of IsIconic(), which can still return the old state here.
        bool changed = false;

        {
            std::lock_guard lock(mutex_);

            changed = registry_.SetMinimized(hwnd, minimized);
        }

        // Do not invoke callbacks while holding mutex_.
        if (changed && window_minimized_callback_)
            window_minimized_callback_(hwnd, minimized);
    }

    void WindowMonitor::HandleForegroundChange(HWND hwnd)
    {
        /*
         * We only consider user-facing top-level windows as valid
         * application windows.
         */
        if (!filter_.Accepts(hwnd))
            return;

        std::optional<WindowInfo> window_info;
        {
            std::lock_guard lock(mutex_);

            /*
             * Make sure the foreground window is also represented in
             * our tracked window set.
             *
             * This can happen if the foreground notification arrives
             * before our SHOW processing.
             */
            window_info = registry_.Find(hwnd);
        }

        // If window slipped past TrackWindow e.g. due to visibility changes,
        // try to add it here.
        if (!window_info)
        {
            if (!TrackWindow(hwnd))
                return;

            std::lock_guard lock(mutex_);
            window_info = registry_.Find(hwnd);

            if (!window_info)
                return;
        }

        {
            std::lock_guard lock(mutex_);

            /*
             * Avoid sending duplicate focus notifications when the same
             * window generates another foreground event.
             */
            if (!registry_.SetFocused(hwnd))
                return;
        }

        /*
         * IMPORTANT:
         *
         * Do not invoke user callbacks while holding mutex_.
         *
         * User callback code may call back into WindowMonitor, which would
         * otherwise deadlock.
         */
        if (window_foreground_callback_)
            window_foreground_callback_(*window_info);
    }

    bool WindowMonitor::TrackWindow(HWND hwnd)
    {
        if (!filter_.Accepts(hwnd))
            return false;

        const WindowInfo window_info = Foca::Windowing::QueryWindowInfo(hwnd);

        bool added = false;

        {
            std::lock_guard lock(mutex_);

            added = registry_.Track(window_info);
        }

        /*
         * Only report the window when it was actually newly added.
         *
         * EVENT_OBJECT_SHOW and the foreground event can both result in
         * TrackWindow() being called for the same HWND.
         */
        if (added && window_added_callback_)
            window_added_callback_(window_info);

        return added;
    }

    void WindowMonitor::UntrackWindow(HWND hwnd)
    {
        bool removed = false;

        {
            std::lock_guard lock(mutex_);

            removed = registry_.Untrack(hwnd);
        }

        /*
         * Do not invoke callbacks while holding mutex_.
         */
        if (removed && window_removed_callback_)
            window_removed_callback_(hwnd);
    }

    bool WindowMonitor::IsApplicationFrameWindow(HWND hwnd)
    {
        return WindowFilter::IsApplicationFrameWindow(hwnd);
    }

    bool WindowMonitor::IsUserFacingWindow(HWND hwnd)
    {
        return WindowFilter::IsUserFacingWindow(hwnd);
    }

    WindowMonitor::WindowInfo WindowMonitor::QueryWindowInfo(HWND hwnd)
    {
        return Foca::Windowing::QueryWindowInfo(hwnd);
    }

    void WindowMonitor::LogWindowInfo(const WindowInfo& window_info)
    {
        Foca::Windowing::LogWindowInfo(window_info);
    }
}
