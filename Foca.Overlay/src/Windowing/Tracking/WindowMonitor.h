#pragma once

#include <deque>
#include <functional>
#include <mutex>
#include <unordered_map>
#include <vector>

#include <Windows.h>

#include "Windowing/Win32/Win32EventSource.h"
#include "Windowing/Policy/WindowFilter.h"
#include "Windowing/Model/WindowInfo.h"
#include "Windowing/Tracking/WindowRegistry.h"


namespace Foca::Windowing
{
    /*
     * Facade over the monitoring pipeline:
     *
     *   WinEventSource -> WindowFilter -> WindowRegistry -> callbacks
     *
     * Owns the lock that protects the registry and guarantees that user
     * callbacks are never invoked while that lock is held.
     */
    class WindowMonitor
    {
    public:
        using WindowInfo = Foca::Windowing::WindowInfo;

        using WindowAddedCallback =
            std::function<void(const WindowInfo&)>;

        using WindowRemovedCallback =
            std::function<void(HWND)>;

        using WindowForegroundCallback =
            std::function<void(const WindowInfo&)>;

        using WindowMinimizedCallback =
            std::function<void(HWND, bool minimized)>;

        using WindowCloakedCallback =
            std::function<void(HWND, bool cloaked)>;

        using WindowMovedCallback =
            std::function<void(HWND)>;

        using ZOrderChangedCallback =
            std::function<void()>;

        struct Callbacks
        {
            WindowAddedCallback on_window_added;
            WindowRemovedCallback on_window_removed;
            WindowForegroundCallback on_window_foreground;
            WindowMinimizedCallback on_window_minimized; // also called when restored
            WindowCloakedCallback on_window_cloaked; // also called when uncloaked
            WindowMovedCallback on_window_moved; // when the user lets go of it
            ZOrderChangedCallback on_z_order_changed;
        };

        explicit WindowMonitor(WindowFilter filter = WindowFilter{});
        ~WindowMonitor();

        WindowMonitor(const WindowMonitor&) = delete;
        WindowMonitor& operator=(const WindowMonitor&) = delete;

        void Initialize(Callbacks callbacks = {});

        /// @brief Enumerates all existing top-level windows and starts tracking
        /// those accepted by the filter.
        void TrackAllExistingWindows();

        void Start();
        void Stop();

        bool IsTrackedWindow(HWND hwnd) const;
        bool IsOpenWindow(HWND hwnd) const; // tracked, and not minimized or cloaked
        bool HasOpenWindow() const;

        std::vector<WindowInfo> GetTrackedWindows() const;
        std::unordered_map<HWND, WindowInfo> GetTrackedWindowsMap() const;

        HWND GetFocusedWindow() const;
        std::deque<HWND> GetFocusHistory() const;

        /// @brief See WindowRegistry::GetUsedWindows().
        std::vector<HWND> GetUsedWindows() const;

        /*
         * Convenience forwarders kept so existing callers keep compiling.
         * They always use the default policy, not an injected filter.
         */
        static bool IsApplicationFrameWindow(HWND hwnd);
        static bool IsUserFacingWindow(HWND hwnd);
        static WindowInfo QueryWindowInfo(HWND hwnd);
        static void LogWindowInfo(const WindowInfo& window_info);

    private:
        void HandleSourceEvent(const WinEventSource::Event& event);
        void HandleForegroundChange(HWND hwnd);
        void HandleMinimizeChange(HWND hwnd, bool minimized);
        void HandleCloakChange(HWND hwnd, bool cloaked);

        /// @return true if the window was newly added.
        bool TrackWindow(HWND hwnd);
        void UntrackWindow(HWND hwnd);

    private:
        WindowAddedCallback window_added_callback_ = nullptr;
        WindowRemovedCallback window_removed_callback_ = nullptr;
        WindowForegroundCallback window_foreground_callback_ = nullptr;
        WindowMinimizedCallback window_minimized_callback_ = nullptr;
        WindowCloakedCallback window_cloaked_callback_ = nullptr;
        WindowMovedCallback window_moved_callback_ = nullptr;
        ZOrderChangedCallback z_order_changed_callback_ = nullptr;

        WindowFilter filter_;

        mutable std::mutex mutex_;
        WindowRegistry registry_;

        /*
         * Must stay the LAST member: its thread calls back into this
         * object, so it has to be stopped and destroyed before the
         * registry and mutex above are destroyed.
         */
        WinEventSource event_source_;
    };
}
