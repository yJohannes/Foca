#pragma once

#include "pch.h"

#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <unordered_map>

#ifdef FOCA_WINDOWING_EXPORTS
#define FOCA_WINDOWING_API __declspec(dllexport)
#else
#define FOCA_WINDOWING_API __declspec(dllimport)
#endif

namespace Foca::Windowing::Platform::Windows
{
    class FOCA_WINDOWING_API WindowMonitor
    {
    public:
        // Information about a user-visible top-level window.
        struct Window
        {
            HWND hWnd;
            DWORD processId;
            std::wstring title;
        };

        WindowMonitor();
        ~WindowMonitor();

        WindowMonitor(const WindowMonitor&) = delete;
        WindowMonitor& operator=(const WindowMonitor&) = delete;

        void Start(); // Starts tracking currently open windows and future changes.
        void Stop(); // Stops tracking and waits for the monitor thread to exit.

        std::vector<Window> GetWindows() const; // Returns a snapshot of all currently tracked windows.

    private:
        static void CALLBACK WinEventProc( // Receives system window creation/destruction events.
            HWINEVENTHOOK hook,
            DWORD event,
            HWND hWnd,
            LONG idObject,
            LONG idChild,
            DWORD eventThread,
            DWORD eventTime
        );

        void HandleEvent(DWORD event, HWND hWnd); // Processes a window creation or destruction event.
        void AddWindow(HWND hWnd); // Adds a window if it is a user-visible application window.
        void RemoveWindow(HWND hWnd); // Removes a window from the current set.

        // Determines whether a window is a user-facing top-level window.
        static bool IsUserWindow(HWND hWnd);
        static Window GetWindowInfo(HWND hWnd);

    private:
        std::unordered_map<HWND, Window> m_windows; // Currently tracked windows, keyed by HWND.

        mutable std::mutex m_mutex; // Protects m_windows from concurrent access.
        std::thread m_thread; // Thread that owns the WinEventHook message loop.

        HANDLE m_stopEvent = nullptr; // Signals the monitor thread to stop.
        HWINEVENTHOOK m_hook = nullptr;
    };
}