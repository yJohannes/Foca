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
            HWND hWnd = nullptr;
            DWORD processId;

            std::wstring title;
            std::wstring className;
            std::wstring executablePath;
        };

        using WindowAddedCallback =
            std::function<void(const WindowInfo&)>;

        using WindowRemovedCallback =
            std::function<void(HWND)>;

        using WindowForegroundCallback =
            std::function<void(const WindowInfo&)>;

        struct WindowMonitorCallbacks
        {
            WindowAddedCallback added;
            WindowRemovedCallback removed;
            WindowForegroundCallback foreground;
        };

        WindowMonitor();
        ~WindowMonitor();

        WindowMonitor(const WindowMonitor&) = delete;
        WindowMonitor& operator=(const WindowMonitor&) = delete;

        void Initialize(WindowMonitorCallbacks callbacks = {});
        void PopulateWindows();

        void Start();
        void Stop();

        bool IsTrackedWindow(HWND hWnd) const;

        std::vector<WindowInfo> GetWindows() const;
        std::unordered_map<HWND, WindowInfo> GetWindowsMap() const;

        HWND GetFocusedWindow() const;
        std::deque<HWND> GetFocusHistory() const;

        static bool IsApplicationFrameWindow(HWND hwnd);
        static bool IsUserWindow(HWND hWnd);
        static WindowInfo GetWindowInfo(HWND hWnd);
        static void PrintWindowInfo(const WindowInfo& wi);

    private:
        static void CALLBACK WinEventProc(
            HWINEVENTHOOK hook,
            DWORD event,
            HWND hWnd,
            LONG idObject,
            LONG idChild,
            DWORD eventThread,
            DWORD eventTime);

        void HandleEvent(
            DWORD event,
            HWND hWnd);

        void HandleForegroundWindow(HWND hWnd);

        bool AddWindow(HWND hWnd);
        void RemoveWindow(HWND hWnd);

    private:
        WindowAddedCallback m_wac = nullptr;
        WindowRemovedCallback m_wrc = nullptr;
        WindowForegroundCallback m_wfc = nullptr;

        std::unordered_map<HWND, WindowInfo> m_windows;

        std::deque<HWND> m_focusHistory;

        static constexpr std::size_t FocusHistoryLimit = 20;

        mutable std::mutex m_mutex;
        std::thread m_thread;
        

        HANDLE m_stopEvent = nullptr;

        /*
         * Hook for:
         *
         * EVENT_OBJECT_CREATE
         * EVENT_OBJECT_SHOW
         * EVENT_OBJECT_DESTROY
         */
        HWINEVENTHOOK m_hook = nullptr;

        /*
         * Hook for:
         *
         * EVENT_SYSTEM_FOREGROUND
         */
        HWINEVENTHOOK m_foregroundHook = nullptr;

        /*
         * The HWND that is currently considered the user's
         * foreground/focused application window.
         */
        HWND m_focusedWindow = nullptr;
    };
}
