#pragma once

#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>
#include <deque>

#include <Windows.h>


namespace Foca::Windowing
{
    class WindowMonitor
    {
    public:
        struct WindowInfo
        {
            HWND hwnd = nullptr;
            DWORD process_id;

            std::wstring title;
            std::wstring class_name;
            std::wstring executable_path;
        };

        using WindowAddedCallback =
            std::function<void(const WindowInfo&)>;

        using WindowRemovedCallback =
            std::function<void(HWND)>;

        using WindowForegroundCallback =
            std::function<void(const WindowInfo&)>;

        struct Callbacks
        {
            WindowAddedCallback on_window_added;
            WindowRemovedCallback on_window_removed;
            WindowForegroundCallback on_window_foreground;
        };

        WindowMonitor();
        ~WindowMonitor();

        WindowMonitor(const WindowMonitor&) = delete;
        WindowMonitor& operator=(const WindowMonitor&) = delete;

        void Initialize(Callbacks callbacks = {});

        /// @brief Enumerates all existing top-level windows and starts tracking
        /// those that are user-facing.
        void TrackAllExistingWindows();

        void Start();
        void Stop();

        bool IsTrackedWindow(HWND hwnd) const;

        std::vector<WindowInfo> GetTrackedWindows() const;
        std::unordered_map<HWND, WindowInfo> GetTrackedWindowsMap() const;

        HWND GetFocusedWindow() const;
        std::deque<HWND> GetFocusHistory() const;

        static bool IsApplicationFrameWindow(HWND hwnd);
        static bool IsUserFacingWindow(HWND hwnd);
        static WindowInfo QueryWindowInfo(HWND hwnd);
        static void LogWindowInfo(const WindowInfo& window_info);

    private:
        static void CALLBACK WinEventHookProc(
            HWINEVENTHOOK hook,
            DWORD event,
            HWND hwnd,
            LONG object_id,
            LONG child_id,
            DWORD event_thread_id,
            DWORD event_time_ms);

        void HandleObjectEvent(
            DWORD event,
            HWND hwnd);

        void HandleForegroundChange(HWND hwnd);

        /// @return true if the window was newly added.
        bool TrackWindow(HWND hwnd);
        void UntrackWindow(HWND hwnd);

    private:
        WindowAddedCallback window_added_callback_ = nullptr;
        WindowRemovedCallback window_removed_callback_ = nullptr;
        WindowForegroundCallback window_foreground_callback_ = nullptr;

        std::unordered_map<HWND, WindowInfo> tracked_windows_;

        std::deque<HWND> focus_history_;

        static constexpr std::size_t max_focus_history_size_ = 20;

        mutable std::mutex mutex_;
        std::thread monitor_thread_;

        HANDLE stop_event_ = nullptr;

        /*
         * Hook for:
         *
         * EVENT_OBJECT_CREATE
         * EVENT_OBJECT_SHOW
         * EVENT_OBJECT_DESTROY
         */
        HWINEVENTHOOK object_event_hook_ = nullptr;

        /*
         * Hook for:
         *
         * EVENT_SYSTEM_FOREGROUND
         */
        HWINEVENTHOOK foreground_event_hook_ = nullptr;

        /*
         * The HWND that is currently considered the user's
         * foreground/focused application window.
         */
        HWND focused_hwnd_ = nullptr;
    };
}

// #pragma once

// #include <functional>
// #include <mutex>
// #include <string>
// #include <thread>
// #include <unordered_map>
// #include <vector>
// #include <deque>

// #include <Windows.h>


// namespace Foca::Windowing
// {
//     class WindowMonitor
//     {
//     public:
//         struct WindowInfo
//         {
//             HWND hWnd = nullptr;
//             DWORD processId;

//             std::wstring title;
//             std::wstring className;
//             std::wstring executablePath;
//         };

//         using WindowAddedCallback =
//             std::function<void(const WindowInfo&)>;

//         using WindowRemovedCallback =
//             std::function<void(HWND)>;

//         using WindowForegroundCallback =
//             std::function<void(const WindowInfo&)>;

//         struct WindowMonitorCallbacks
//         {
//             WindowAddedCallback added;
//             WindowRemovedCallback removed;
//             WindowForegroundCallback foreground;
//         };

//         WindowMonitor();
//         ~WindowMonitor();

//         WindowMonitor(const WindowMonitor&) = delete;
//         WindowMonitor& operator=(const WindowMonitor&) = delete;

//         void Initialize(WindowMonitorCallbacks callbacks = {});
//         void PopulateWindows();

//         void Start();
//         void Stop();

//         bool IsTrackedWindow(HWND hWnd) const;

//         std::vector<WindowInfo> GetWindows() const;
//         std::unordered_map<HWND, WindowInfo> GetWindowsMap() const;

//         HWND GetFocusedWindow() const;
//         std::deque<HWND> GetFocusHistory() const;

//         static bool IsApplicationFrameWindow(HWND hwnd);
//         static bool IsUserWindow(HWND hWnd);
//         static WindowInfo GetWindowInfo(HWND hWnd);
//         static void PrintWindowInfo(const WindowInfo& wi);

//     private:
//         static void CALLBACK WinEventProc(
//             HWINEVENTHOOK hook,
//             DWORD event,
//             HWND hWnd,
//             LONG idObject,
//             LONG idChild,
//             DWORD eventThread,
//             DWORD eventTime);

//         void HandleEvent(
//             DWORD event,
//             HWND hWnd);

//         void HandleForegroundWindow(HWND hWnd);

//         bool AddWindow(HWND hWnd);
//         void RemoveWindow(HWND hWnd);

//     private:
//         WindowAddedCallback m_wac = nullptr;
//         WindowRemovedCallback m_wrc = nullptr;
//         WindowForegroundCallback m_wfc = nullptr;

//         std::unordered_map<HWND, WindowInfo> m_windows;

//         std::deque<HWND> m_focusHistory;

//         static constexpr std::size_t FocusHistoryLimit = 20;

//         mutable std::mutex m_mutex;
//         std::thread m_thread;

//         HANDLE m_stopEvent = nullptr;

//         /*
//          * Hook for:
//          *
//          * EVENT_OBJECT_CREATE
//          * EVENT_OBJECT_SHOW
//          * EVENT_OBJECT_DESTROY
//          */
//         HWINEVENTHOOK m_hook = nullptr;

//         /*
//          * Hook for:
//          *
//          * EVENT_SYSTEM_FOREGROUND
//          */
//         HWINEVENTHOOK m_foregroundHook = nullptr;

//         /*
//          * The HWND that is currently considered the user's
//          * foreground/focused application window.
//          */
//         HWND m_focusedWindow = nullptr;
//     };
// }
