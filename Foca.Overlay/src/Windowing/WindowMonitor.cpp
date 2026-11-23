#include "pch.h"
#include "Windowing/WindowMonitor.h"

#include <shobjidl.h>
#include <shobjidl_core.h>
#include <propkey.h>


#include "Core/Log.h"

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "Shell32.lib")
#pragma comment(lib, "dwmapi.lib")


namespace
{
    /*
     * WinEvent hooks are delivered through the thread that installed
     * the hook when WINEVENT_OUTOFCONTEXT is used.
     *
     * We use this map to find the WindowMonitor instance associated
     * with each hook.
     */
    std::mutex hook_to_monitor_mutex;

    std::unordered_map<
        HWINEVENTHOOK,
        Foca::Windowing::WindowMonitor*> hook_to_monitor;
}


namespace Foca::Windowing
{

    WindowMonitor::WindowMonitor()
    {}

    WindowMonitor::~WindowMonitor()
    {
        Stop();

        if (stop_event_)
        {
            ::CloseHandle(stop_event_);
            stop_event_ = nullptr;
        }
    }

    void WindowMonitor::Initialize(Callbacks callbacks)
    {
        window_added_callback_ = std::move(callbacks.on_window_added);
        window_removed_callback_ = std::move(callbacks.on_window_removed);
        window_foreground_callback_ = std::move(callbacks.on_window_foreground);

        stop_event_ = ::CreateEventW(
            nullptr,
            TRUE,
            FALSE,
            nullptr
        );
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
        if (monitor_thread_.joinable())
            return;

        if (!stop_event_)
            return;

        ::ResetEvent(stop_event_);

        // Synchronous initial state.
        TrackAllExistingWindows();

        // Asynchronous monitoring.
        monitor_thread_ = std::thread([this]()
            {
                // Maybe even include EVENT_OBJECT_REORDER.
                // Also If you also want minimized windows to drop out of tracking,
                // you'd need EVENT_SYSTEM_MINIMIZESTART and EVENT_SYSTEM_MINIMIZEEND.
                // I skip minimized windows when raising, but they stay in their layer.
                object_event_hook_ = ::SetWinEventHook(
                    EVENT_OBJECT_CREATE, EVENT_OBJECT_HIDE,
                    nullptr,
                    &WindowMonitor::WinEventHookProc,
                    0, 0,
                    WINEVENT_OUTOFCONTEXT);

                if (!object_event_hook_)
                    return;

                foreground_event_hook_ = ::SetWinEventHook(
                    EVENT_SYSTEM_FOREGROUND,
                    EVENT_SYSTEM_FOREGROUND,
                    nullptr,
                    &WindowMonitor::WinEventHookProc,
                    0,
                    0,
                    WINEVENT_OUTOFCONTEXT
                );

                if (!foreground_event_hook_)
                {
                    ::UnhookWinEvent(object_event_hook_);
                    object_event_hook_ = nullptr;

                    return;
                }

                {
                    std::lock_guard lock(hook_to_monitor_mutex);

                    hook_to_monitor.emplace(object_event_hook_, this);
                    hook_to_monitor.emplace(foreground_event_hook_, this);
                }

                // Monitoring remains asynchronous from here onward.
                MSG msg{};

                while (::WaitForSingleObject(
                    stop_event_,
                    0) == WAIT_TIMEOUT)
                {
                    while (::PeekMessageW(
                        &msg,
                        nullptr,
                        0,
                        0,
                        PM_REMOVE))
                    {
                        /*
                         * WM_QUIT is not expected to be used for stopping
                         * this monitor, but don't accidentally dispatch it
                         * as an ordinary message.
                         */
                        if (msg.message == WM_QUIT)
                            continue;

                        ::TranslateMessage(&msg);
                        ::DispatchMessageW(&msg);
                    }

                    /*
                     * Avoid spinning at 100% CPU while still keeping
                     * foreground/window notifications responsive.
                     */
                    ::Sleep(1);
                }

                {
                    std::lock_guard lock(hook_to_monitor_mutex);

                    if (object_event_hook_)
                        hook_to_monitor.erase(object_event_hook_);

                    if (foreground_event_hook_)
                        hook_to_monitor.erase(foreground_event_hook_);
                }

                if (foreground_event_hook_)
                {
                    ::UnhookWinEvent(foreground_event_hook_);
                    foreground_event_hook_ = nullptr;
                }

                if (object_event_hook_)
                {
                    ::UnhookWinEvent(object_event_hook_);
                    object_event_hook_ = nullptr;
                }
            });
    }


    void WindowMonitor::Stop()
    {
        if (!monitor_thread_.joinable())
            return;

        ::SetEvent(stop_event_);

        monitor_thread_.join();

        /*
         * The monitor thread has finished processing all events and
         * has already removed/unhooked its WinEvent hooks.
         */
        {
            std::lock_guard lock(mutex_);

            focused_hwnd_ = nullptr;
        }
    }


    bool WindowMonitor::IsTrackedWindow(HWND hwnd) const
    {
        std::lock_guard lock(mutex_);

        return tracked_windows_.contains(hwnd);
    }


    HWND WindowMonitor::GetFocusedWindow() const
    {
        std::lock_guard lock(mutex_);

        return focused_hwnd_;
    }

    std::deque<HWND> WindowMonitor::GetFocusHistory() const
    {
        std::lock_guard lock(mutex_);

        return focus_history_;
    }


    void CALLBACK WindowMonitor::WinEventHookProc(
        HWINEVENTHOOK hook,
        DWORD event,
        HWND hwnd,
        LONG object_id,
        LONG child_id,
        DWORD /*event_thread_id*/,
        DWORD /*event_time_ms*/)
    {
        WindowMonitor* monitor = nullptr;

        /*
         * Find the monitor associated with this hook.
         */
        {
            std::lock_guard lock(hook_to_monitor_mutex);

            const auto it = hook_to_monitor.find(hook);

            if (it != hook_to_monitor.end())
                monitor = it->second;
        }

        if (!monitor)
            return;

        /*
         * EVENT_SYSTEM_FOREGROUND is a system event rather than an
         * EVENT_OBJECT_* event.
         *
         * Therefore it must be handled before checking OBJID_WINDOW
         * and CHILDID_SELF.
         */
        if (event == EVENT_SYSTEM_FOREGROUND)
        {
            if (hwnd)
                monitor->HandleForegroundChange(hwnd);

            return;
        }

        /*
         * All remaining events are object events.
         *
         * We only care about the actual top-level window object, not
         * child objects or accessibility objects.
         */
        if (object_id != OBJID_WINDOW ||
            child_id != CHILDID_SELF ||
            !hwnd)
        {
            return;
        }

        monitor->HandleObjectEvent(
            event,
            hwnd
        );
    }


    void WindowMonitor::HandleObjectEvent(
        DWORD event,
        HWND hwnd)
    {
        switch (event)
        {
        //case EVENT_OBJECT_CREATE: // Don't add yet
        case EVENT_OBJECT_SHOW:
            /*
             * CREATE can happen while the window is still invisible.
             *
             * SHOW gives us another opportunity to add the window once
             * it becomes visible.
             */
            TrackWindow(hwnd);
            break;

        case EVENT_OBJECT_HIDE:
        case EVENT_OBJECT_DESTROY:
            UntrackWindow(hwnd);
            break;

        default:
            break;
        }
    }


    void WindowMonitor::HandleForegroundChange(HWND hwnd)
    {
        /*
         * We only consider user-facing top-level windows as valid
         * application windows.
         */
        if (!IsUserFacingWindow(hwnd))
            return;

        WindowInfo window_info;
        {
            std::lock_guard lock(mutex_);

            /*
             * Make sure the foreground window is also represented in
             * our tracked window set.
             *
             * This can happen if the foreground notification arrives
             * before our CREATE/SHOW processing.
             */
            const auto it = tracked_windows_.find(hwnd);

            if (it != tracked_windows_.end())
                window_info = it->second;
        }

        // If window slipped past TrackWindow e.g. due to visibility changes,
        // try to add it here.
        if (!window_info.hwnd)
        {
            if (!TrackWindow(hwnd))
                return;

            std::lock_guard lock(mutex_);
            window_info = tracked_windows_.at(hwnd);
        }

        {
            std::lock_guard lock(mutex_);

            /*
            * Avoid sending duplicate focus notifications when the same
            * window generates another foreground event.
            */
            if (focused_hwnd_ == hwnd)
                return;

            focused_hwnd_ = hwnd;

            std::erase(focus_history_, hwnd);
            focus_history_.push_front(hwnd);

            if (focus_history_.size() > max_focus_history_size_)
                focus_history_.pop_back();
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
            window_foreground_callback_(window_info);
    }


    bool WindowMonitor::TrackWindow(HWND hwnd)
    {
        if (!IsUserFacingWindow(hwnd))
            return false;

        WindowInfo window_info = QueryWindowInfo(hwnd);

        bool added = false;

        {
            std::lock_guard lock(mutex_);

            const auto [it, inserted] =
                tracked_windows_.insert_or_assign(
                    hwnd,
                    std::move(window_info)
                );

            added = inserted;

            /*
             * The callback below should receive the actual stored object.
             */
            if (added && window_added_callback_)
            {
                window_info = it->second;
            }
        }

        /*
         * Only report the window when it was actually newly added.
         *
         * EVENT_OBJECT_CREATE and EVENT_OBJECT_SHOW can both result in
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

            const auto it = tracked_windows_.find(hwnd);

            if (it == tracked_windows_.end())
                return;

            tracked_windows_.erase(it);

            // Remove stale references from focus history.
            std::erase(focus_history_, hwnd);

            /*
             * If the focused window was destroyed, clear the cached
             * foreground HWND.
             */
            if (focused_hwnd_ == hwnd)
                focused_hwnd_ = nullptr;

            removed = true;
        }

        /*
         * Do not invoke callbacks while holding mutex_.
         */
        if (removed && window_removed_callback_)
            window_removed_callback_(hwnd);
    }


    std::vector<WindowMonitor::WindowInfo> WindowMonitor::GetTrackedWindows() const
    {
        std::lock_guard lock(mutex_);

        std::vector<WindowInfo> window_infos;

        window_infos.reserve(tracked_windows_.size());

        for (const auto& [hwnd, window_info] : tracked_windows_)
            window_infos.push_back(window_info);

        return window_infos;
    }

    std::unordered_map<HWND, WindowMonitor::WindowInfo> WindowMonitor::GetTrackedWindowsMap() const
    {
        std::lock_guard lock(mutex_);
        return tracked_windows_;
    }

    bool WindowMonitor::IsApplicationFrameWindow(HWND hwnd)
    {
        wchar_t class_name[256]{};

        GetClassNameW(hwnd, class_name, std::size(class_name));

        return wcscmp(class_name, L"ApplicationFrameWindow") == 0;
    }


    bool WindowMonitor::IsUserFacingWindow(HWND hwnd)
    {
        auto reject = [&](std::string_view reason)
        {
            FOCA_LOG_TRACE(
                "Rejected foreground HWND={:#x} for the reason: {}",
                reinterpret_cast<std::uintptr_t>(hwnd),
                reason);

            LogWindowInfo(QueryWindowInfo(hwnd));

            FOCA_LOG_TRACE("");

            return false;
        };

        if (!hwnd || !::IsWindow(hwnd))
            return reject("Rejected: invalid HWND");

        /*
         * Only visible windows are considered user-facing.
         */
        if (!::IsWindowVisible(hwnd))
            return reject("Rejected: not visible");

        /*
         * Don't include child windows.
         */
        const auto style = ::GetWindowLongPtrW(hwnd, GWL_STYLE);
        if (style & WS_CHILD)
            return reject("Rejected: WS_CHILD");

        /*
         * Don't include tool/helper windows.
         */
        const auto ex_style = ::GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
        if (ex_style & WS_EX_TOOLWINDOW)
            return reject("Rejected: WS_EX_TOOLWINDOW");

        /*
         * THIS COULD CAUSE PROBLEMS WITH CERTAIN APPS.
         * IT WAS ADDED DUE TO BROWSER TOOLTIPS STEALING FOCUS.
         */
        if (ex_style & WS_EX_NOACTIVATE)
            return reject("Rejected: WS_EX_NOACTIVATE");

        /*
         * Don't include owned popup/helper windows.
         */
        HWND owner_hwnd = ::GetWindow(hwnd, GW_OWNER);
        if (owner_hwnd)
        {
            reject("");

            FOCA_LOG_DEBUG(
                "Rejected: owner HWND={:#x}",
                reinterpret_cast<std::uintptr_t>(owner_hwnd));

            return false;
        }

        /*
         * Don't include DWM-cloaked windows.
         *
         * This is useful for windows belonging to applications that are
         * currently hidden/suspended by the shell or virtual desktop
         * infrastructure.
         */
        DWORD cloaked = 0;

        const HRESULT hr = ::DwmGetWindowAttribute(
            hwnd,
            DWMWA_CLOAKED,
            &cloaked,
            sizeof(cloaked));

        if (SUCCEEDED(hr) && cloaked)
        {
            if (!IsApplicationFrameWindow(hwnd))
            {
                FOCA_LOG_DEBUG("Rejected: cloaked={} + not ApplicationFrameWindow", cloaked);
                return reject("owned window");
            }
        }

        return true;
    }


    WindowMonitor::WindowInfo WindowMonitor::QueryWindowInfo(HWND hwnd)
    {
        WindowInfo window_info{};

        window_info.hwnd = hwnd;

        /*
         * Process ID
         */
        ::GetWindowThreadProcessId(
            hwnd,
            &window_info.process_id
        );

        /*
         * Window title
         */
        const int title_length =
            ::GetWindowTextLengthW(hwnd);

        if (title_length > 0)
        {
            /*
             * Allocate space for the terminating null character too.
             */
            window_info.title.resize(
                static_cast<size_t>(title_length) + 1
            );

            const int actual_length =
                ::GetWindowTextW(
                    hwnd,
                    window_info.title.data(),
                    title_length + 1
                );

            window_info.title.resize(
                static_cast<size_t>(actual_length)
            );
        }

        /*
         * Window class name
         */
        {
            wchar_t class_name[256]{};

            const int length =
                ::GetClassNameW(
                    hwnd,
                    class_name,
                    static_cast<int>(std::size(class_name))
                );

            if (length > 0)
            {
                window_info.class_name.assign(
                    class_name,
                    static_cast<size_t>(length)
                );
            }
        }

        /*
         * Executable path
         */
        if (window_info.process_id != 0)
        {
            HANDLE process = ::OpenProcess(
                PROCESS_QUERY_LIMITED_INFORMATION,
                FALSE,
                window_info.process_id
            );

            if (process)
            {
                DWORD buffer_size = 32768;

                std::wstring path;
                path.resize(buffer_size);

                if (::QueryFullProcessImageNameW(
                    process,
                    0,
                    path.data(),
                    &buffer_size))
                {
                    path.resize(buffer_size);
                    window_info.executable_path = std::move(path);
                }

                ::CloseHandle(process);
            }
        }

        return window_info;
    }

    void WindowMonitor::LogWindowInfo(const WindowMonitor::WindowInfo& window_info)
    {
        FOCA_LOG_DEBUG(
            "WindowInfo: hWnd={}, title='{}', processId={}, className='{}', executablePath='{}'",
            static_cast<void*>(window_info.hwnd),
            std::string(window_info.title.begin(), window_info.title.end()),
            window_info.process_id,
            std::string(window_info.class_name.begin(), window_info.class_name.end()),
            std::string(window_info.executable_path.begin(), window_info.executable_path.end())
        );
    }

} // namespace Foca::Windowing

// #include "pch.h"
// #include "Windowing/WindowMonitor.h"

// #include <shobjidl.h>
// #include <shobjidl_core.h>
// #include <propkey.h>
// //#include <propvarutil.h>


// #include "Core/Log.h"

// #pragma comment(lib, "user32.lib")
// #pragma comment(lib, "Shell32.lib")
// #pragma comment(lib, "dwmapi.lib")


// namespace
// {
//     /*
//      * WinEvent hooks are delivered through the thread that installed
//      * the hook when WINEVENT_OUTOFCONTEXT is used.
//      *
//      * We use this map to find the WindowMonitor instance associated
//      * with each hook.
//      */
//     std::mutex hookMutex;

//     std::unordered_map<
//         HWINEVENTHOOK,
//         Foca::Windowing::WindowMonitor*> hooks;
// }


// namespace Foca::Windowing
// {

//     WindowMonitor::WindowMonitor()
//     {}

//     WindowMonitor::~WindowMonitor()
//     {
//         Stop();

//         if (m_stopEvent)
//         {
//             ::CloseHandle(m_stopEvent);
//             m_stopEvent = nullptr;
//         }
//     }

//     void WindowMonitor::Initialize(WindowMonitorCallbacks callbacks)
//     {
//         m_wac = std::move(callbacks.added);
//         m_wrc = std::move(callbacks.removed);
//         m_wfc = std::move(callbacks.foreground);

//         m_stopEvent = ::CreateEventW(
//             nullptr,
//             TRUE,
//             FALSE,
//             nullptr
//         );
//     }

//     void WindowMonitor::PopulateWindows()
//     {
//         ::EnumWindows(
//             [](HWND hWnd, LPARAM param) -> BOOL
//             {
//                 auto* monitor =
//                     reinterpret_cast<WindowMonitor*>(param);

//                 monitor->AddWindow(hWnd);

//                 return TRUE;
//             },
//             reinterpret_cast<LPARAM>(this)
//         );
//     }

//     void WindowMonitor::Start()
//     {
//         if (m_thread.joinable())
//             return;

//         if (!m_stopEvent)
//             return;

//         ::ResetEvent(m_stopEvent);

//         // Synchronous initial state.
//         PopulateWindows();

//         // Asynchronous monitoring.
//         m_thread = std::thread([this]()
//             {
//                 // Maybe even include EVENT_OBJECT_REORDER.
//                 // Also If you also want minimized windows to drop out of tracking,
//                 // you'd need EVENT_SYSTEM_MINIMIZESTART and EVENT_SYSTEM_MINIMIZEEND.
//                 // I skip minimized windows when raising, but they stay in their layer.
//                 m_hook = ::SetWinEventHook(
//                     EVENT_OBJECT_CREATE, EVENT_OBJECT_HIDE,
//                     nullptr,
//                     &WindowMonitor::WinEventProc,
//                     0, 0,
//                     WINEVENT_OUTOFCONTEXT);

//                 // m_hook = ::SetWinEventHook(
//                 //     EVENT_OBJECT_CREATE,
//                 //     EVENT_OBJECT_SHOW,
//                 //     nullptr,
//                 //     &WindowMonitor::WinEventProc,
//                 //     0,
//                 //     0,
//                 //     WINEVENT_OUTOFCONTEXT
//                 // );

//                 if (!m_hook)
//                     return;

//                 m_foregroundHook = ::SetWinEventHook(
//                     EVENT_SYSTEM_FOREGROUND,
//                     EVENT_SYSTEM_FOREGROUND,
//                     nullptr,
//                     &WindowMonitor::WinEventProc,
//                     0,
//                     0,
//                     WINEVENT_OUTOFCONTEXT
//                 );

//                 if (!m_foregroundHook)
//                 {
//                     ::UnhookWinEvent(m_hook);
//                     m_hook = nullptr;

//                     return;
//                 }

//                 {
//                     std::lock_guard lock(hookMutex);

//                     hooks.emplace(m_hook, this);
//                     hooks.emplace(m_foregroundHook, this);
//                 }

//                 //PopulateWindows();

//                 // Triger no need to wait for s
//                 //const HWND foregroundWindow =
//                     //::GetForegroundWindow();

//                 //if (foregroundWindow)
//                     //HandleForegroundWindow(foregroundWindow);

//                 // Monitoring remains asynchronous from here onward.
//                 MSG msg{};

//                 while (::WaitForSingleObject(
//                     m_stopEvent,
//                     0) == WAIT_TIMEOUT)
//                 {
//                     while (::PeekMessageW(
//                         &msg,
//                         nullptr,
//                         0,
//                         0,
//                         PM_REMOVE))
//                     {
//                         /*
//                          * WM_QUIT is not expected to be used for stopping
//                          * this monitor, but don't accidentally dispatch it
//                          * as an ordinary message.
//                          */
//                         if (msg.message == WM_QUIT)
//                             continue;

//                         ::TranslateMessage(&msg);
//                         ::DispatchMessageW(&msg);
//                     }

//                     /*
//                      * Avoid spinning at 100% CPU while still keeping
//                      * foreground/window notifications responsive.
//                      */
//                     ::Sleep(1);
//                 }

//                 {
//                     std::lock_guard lock(hookMutex);

//                     if (m_hook)
//                         hooks.erase(m_hook);

//                     if (m_foregroundHook)
//                         hooks.erase(m_foregroundHook);
//                 }

//                 if (m_foregroundHook)
//                 {
//                     ::UnhookWinEvent(m_foregroundHook);
//                     m_foregroundHook = nullptr;
//                 }

//                 if (m_hook)
//                 {
//                     ::UnhookWinEvent(m_hook);
//                     m_hook = nullptr;
//                 }
//             });
//     }


//     void WindowMonitor::Stop()
//     {
//         if (!m_thread.joinable())
//             return;

//         ::SetEvent(m_stopEvent);

//         m_thread.join();

//         /*
//          * The monitor thread has finished processing all events and
//          * has already removed/unhooked its WinEvent hooks.
//          */
//         {
//             std::lock_guard lock(m_mutex);

//             m_focusedWindow = nullptr;
//         }
//     }


//     bool WindowMonitor::IsTrackedWindow(HWND hWnd) const
//     {
//         std::lock_guard lock(m_mutex);

//         return m_windows.contains(hWnd);
//     }


//     HWND WindowMonitor::GetFocusedWindow() const
//     {
//         std::lock_guard lock(m_mutex);

//         return m_focusedWindow;
//     }

//     std::deque<HWND> WindowMonitor::GetFocusHistory() const
//     {
//         std::lock_guard lock(m_mutex);

//         return m_focusHistory;
//     }



//     void CALLBACK WindowMonitor::WinEventProc(
//         HWINEVENTHOOK hook,
//         DWORD event,
//         HWND hWnd,
//         LONG idObject,
//         LONG idChild,
//         DWORD /*eventThread*/,
//         DWORD /*eventTime*/)
//     {
//         WindowMonitor* monitor = nullptr;

//         /*
//          * Find the monitor associated with this hook.
//          */
//         {
//             std::lock_guard lock(hookMutex);

//             const auto it = hooks.find(hook);

//             if (it != hooks.end())
//                 monitor = it->second;
//         }

//         if (!monitor)
//             return;

//         /*
//          * EVENT_SYSTEM_FOREGROUND is a system event rather than an
//          * EVENT_OBJECT_* event.
//          *
//          * Therefore it must be handled before checking OBJID_WINDOW
//          * and CHILDID_SELF.
//          */
//         if (event == EVENT_SYSTEM_FOREGROUND)
//         {
//             if (hWnd)
//                 monitor->HandleForegroundWindow(hWnd);

//             return;
//         }

//         /*
//          * All remaining events are object events.
//          *
//          * We only care about the actual top-level window object, not
//          * child objects or accessibility objects.
//          */
//         if (idObject != OBJID_WINDOW ||
//             idChild != CHILDID_SELF ||
//             !hWnd)
//         {
//             return;
//         }

//         monitor->HandleEvent(
//             event,
//             hWnd
//         );
//     }


//     void WindowMonitor::HandleEvent(
//         DWORD event,
//         HWND hWnd)
//     {
//         switch (event)
//         {
//         //case EVENT_OBJECT_CREATE: // Don't add yet
//         case EVENT_OBJECT_SHOW:
//             /*
//              * CREATE can happen while the window is still invisible.
//              *
//              * SHOW gives us another opportunity to add the window once
//              * it becomes visible.
//              */
//             AddWindow(hWnd);
//             break;

//         case EVENT_OBJECT_HIDE:
//         case EVENT_OBJECT_DESTROY:
//             RemoveWindow(hWnd);
//             break;

//         default:
//             break;
//         }
//     }


//     void WindowMonitor::HandleForegroundWindow(HWND hWnd)
//     {
//         /*
//          * We only consider user-facing top-level windows as valid
//          * application windows.
//          */
//         if (!IsUserWindow(hWnd))
//             return;

//         WindowInfo window;
//         {
//             std::lock_guard lock(m_mutex);

//             /*
//              * Make sure the foreground window is also represented in
//              * our tracked window set.
//              *
//              * This can happen if the foreground notification arrives
//              * before our CREATE/SHOW processing.
//              */
//             const auto it = m_windows.find(hWnd);

//             if (it != m_windows.end())
//                 window = it->second;
//         }

//         // If window slipped past AddWindow e.g. due to visibility changes,
//         // try to add it here.
//         if (!window.hWnd)
//         {
//             if (!AddWindow(hWnd))
//                 return;

//             std::lock_guard lock(m_mutex);
//             window = m_windows.at(hWnd);
//         }

//         {
//             std::lock_guard lock(m_mutex);

//             /*
//             * Avoid sending duplicate focus notifications when the same
//             * window generates another foreground event.
//             */
//             if (m_focusedWindow == hWnd)
//                 return;

//             m_focusedWindow = hWnd;

//             std::erase(m_focusHistory, hWnd);
//             m_focusHistory.push_front(hWnd);

//             if (m_focusHistory.size() > FocusHistoryLimit)
//                 m_focusHistory.pop_back();
//         }

//         /*
//          * IMPORTANT:
//          *
//          * Do not invoke user callbacks while holding m_mutex.
//          *
//          * User callback code may call back into WindowMonitor, which would
//          * otherwise deadlock.
//          */
//         if (m_wfc)
//             m_wfc(window);
//     }


//     bool WindowMonitor::AddWindow(HWND hWnd)
//     {
//         if (!IsUserWindow(hWnd))
//             return false;

//         WindowInfo window = GetWindowInfo(hWnd);

//         bool added = false;

//         {
//             std::lock_guard lock(m_mutex);

//             const auto [it, inserted] =
//                 m_windows.insert_or_assign(
//                     hWnd,
//                     std::move(window)
//                 );

//             added = inserted;

//             /*
//              * The callback below should receive the actual stored object.
//              */
//             if (added && m_wac)
//             {
//                 window = it->second;
//             }
//         }

//         /*
//          * Only report the window when it was actually newly added.
//          *
//          * EVENT_OBJECT_CREATE and EVENT_OBJECT_SHOW can both result in
//          * AddWindow() being called for the same HWND.
//          */
//         if (added && m_wac)
//             m_wac(window);

//         return added;
//     }


//     void WindowMonitor::RemoveWindow(HWND hWnd)
//     {
//         bool removed = false;

//         {
//             std::lock_guard lock(m_mutex);

//             const auto it = m_windows.find(hWnd);

//             if (it == m_windows.end())
//                 return;

//             m_windows.erase(it);


//             // Remove stale references from focus history.
//             std::erase(m_focusHistory, hWnd);

//             /*
//              * If the focused window was destroyed, clear the cached
//              * foreground HWND.
//              */
//             if (m_focusedWindow == hWnd)
//                 m_focusedWindow = nullptr;

//             removed = true;
//         }

//         /*
//          * Do not invoke callbacks while holding m_mutex.
//          */
//         if (removed && m_wrc)
//             m_wrc(hWnd);
//     }


//     std::vector<WindowMonitor::WindowInfo> WindowMonitor::GetWindows() const
//     {
//         std::lock_guard lock(m_mutex);

//         std::vector<WindowInfo> result;

//         result.reserve(m_windows.size());

//         for (const auto& [hWnd, window] : m_windows)
//             result.push_back(window);

//         return result;
//     }

//     std::unordered_map<HWND, WindowMonitor::WindowInfo> WindowMonitor::GetWindowsMap() const
//     {
//         std::lock_guard lock(m_mutex);
//         return m_windows;
//     }

//     bool WindowMonitor::IsApplicationFrameWindow(HWND hwnd)
//     {
//         wchar_t className[256]{};

//         GetClassNameW(hwnd, className, std::size(className));

//         return wcscmp(className, L"ApplicationFrameWindow") == 0;
//     }


//     bool WindowMonitor::IsUserWindow(HWND hWnd)
//     {
//         auto Reject = [&](std::string_view reason)
//         {
//             FOCA_LOG_TRACE(
//                 "Rejected foreground HWND={:#x} for the reason: {}",
//                 reinterpret_cast<std::uintptr_t>(hWnd),
//                 reason);

//             PrintWindowInfo(Foca::Windowing::WindowMonitor::GetWindowInfo(hWnd));

//             FOCA_LOG_TRACE("");

//             return false;
//         };

//         if (!hWnd || !::IsWindow(hWnd))
//             return Reject("Rejected: invalid HWND");

//         /*
//          * Only visible windows are considered user-facing.
//          */
//         if (!::IsWindowVisible(hWnd))
//             return Reject("Rejected: not visible");

//         /*
//          * Don't include child windows.
//          */
//         const auto style = ::GetWindowLongPtrW(hWnd, GWL_STYLE);
//         if (style & WS_CHILD)
//             return Reject("Rejected: WS_CHILD");

//         /*
//          * Don't include tool/helper windows.
//          */
//         const auto exStyle = ::GetWindowLongPtrW(hWnd, GWL_EXSTYLE);
//         if (exStyle & WS_EX_TOOLWINDOW)
//             return Reject("Rejected: WS_EX_TOOLWINDOW");

//         /*
//          * THIS COULD CAUSE PROBLEMS WITH CERTAIN APPS.
//          * IT WAS ADDED DUE TO BROWSER TOOLTIPS STEALING FOCUS.
//          */
//         if (exStyle & WS_EX_NOACTIVATE)
//             return Reject("Rejected: WS_EX_NOACTIVATE");

//         /*
//          * Don't include owned popup/helper windows.
//          */
//         HWND owner = ::GetWindow(hWnd, GW_OWNER);
//         if (owner)
//         {
//             Reject("");

//             FOCA_LOG_DEBUG(
//                 "Rejected: owner HWND={:#x}",
//                 reinterpret_cast<std::uintptr_t>(owner));

//             return false;
//         }

//         /*
//          * Don't include DWM-cloaked windows.
//          *
//          * This is useful for windows belonging to applications that are
//          * currently hidden/suspended by the shell or virtual desktop
//          * infrastructure.
//          */
//         DWORD cloaked = 0;

//         const HRESULT hr = ::DwmGetWindowAttribute(
//             hWnd,
//             DWMWA_CLOAKED,
//             &cloaked,
//             sizeof(cloaked));

//         if (SUCCEEDED(hr) && cloaked)
//         {
//             if (!IsApplicationFrameWindow(hWnd))
//             {
//                 FOCA_LOG_DEBUG("Rejected: cloaked={} + not ApplicationFrameWindow", cloaked);
//                 return Reject("owned window");
//             }
//         }

//         return true;
//     }


//     WindowMonitor::WindowInfo WindowMonitor::GetWindowInfo(HWND hWnd)
//     {
//         WindowInfo window{};

//         window.hWnd = hWnd;

//         /*
//          * Process ID
//          */
//         ::GetWindowThreadProcessId(
//             hWnd,
//             &window.processId
//         );

//         /*
//          * Window title
//          */
//         const int titleLength =
//             ::GetWindowTextLengthW(hWnd);

//         if (titleLength > 0)
//         {
//             /*
//              * Allocate space for the terminating null character too.
//              */
//             window.title.resize(
//                 static_cast<size_t>(titleLength) + 1
//             );

//             const int actualLength =
//                 ::GetWindowTextW(
//                     hWnd,
//                     window.title.data(),
//                     titleLength + 1
//                 );

//             window.title.resize(
//                 static_cast<size_t>(actualLength)
//             );
//         }

//         /*
//          * Window class name
//          */
//         {
//             wchar_t className[256]{};

//             const int length =
//                 ::GetClassNameW(
//                     hWnd,
//                     className,
//                     static_cast<int>(std::size(className))
//                 );

//             if (length > 0)
//             {
//                 window.className.assign(
//                     className,
//                     static_cast<size_t>(length)
//                 );
//             }
//         }

//         /*
//          * Executable path
//          */
//         if (window.processId != 0)
//         {
//             HANDLE process = ::OpenProcess(
//                 PROCESS_QUERY_LIMITED_INFORMATION,
//                 FALSE,
//                 window.processId
//             );

//             if (process)
//             {
//                 DWORD bufferSize = 32768;

//                 std::wstring path;
//                 path.resize(bufferSize);

//                 if (::QueryFullProcessImageNameW(
//                     process,
//                     0,
//                     path.data(),
//                     &bufferSize))
//                 {
//                     path.resize(bufferSize);
//                     window.executablePath = std::move(path);
//                 }

//                 ::CloseHandle(process);
//             }
//         }

//         return window;
//     }

//     void WindowMonitor::PrintWindowInfo(const WindowMonitor::WindowInfo& wi)
//     {
//         FOCA_LOG_DEBUG(
//             "WindowInfo: hWnd={}, title='{}', processId={}, className='{}', executablePath='{}'",
//             static_cast<void*>(wi.hWnd),
//             std::string(wi.title.begin(), wi.title.end()),
//             wi.processId,
//             std::string(wi.className.begin(), wi.className.end()),
//             std::string(wi.executablePath.begin(), wi.executablePath.end())
//         );
//     }

// } // namespace Foca::Windowing
