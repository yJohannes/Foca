#pragma once

#include <functional>
#include <thread>

#include <Windows.h>


namespace Foca::Windowing
{
    /*
     * Owns the WinEvent hooks and the thread that pumps their messages.
     *
     * It knows nothing about filtering, tracking or focus history. It only
     * decodes raw WinEvents into a small set of events and delivers them,
     * on the source's own thread, to the handler passed to Start().
     */
    class WinEventSource
    {
    public:
        enum class EventKind
        {
            WindowShown,
            WindowHidden,
            WindowDestroyed,
            ForegroundChanged,
            MinimizeStarted,
            MinimizeEnded,  // restored
            MoveEnded,      // the user let go after moving or resizing the window
            WindowCloaked,  // on another virtual desktop, or closing
            WindowUncloaked,
            ZOrderChanged,  // some top-level window moved up or down
        };

        struct Event
        {
            EventKind kind;
            HWND hwnd;
        };

        using EventHandler = std::function<void(const Event&)>;

        WinEventSource();
        ~WinEventSource();

        WinEventSource(const WinEventSource&) = delete;
        WinEventSource& operator=(const WinEventSource&) = delete;

        /// @brief Starts the hook thread. Does nothing if already started.
        void Start(EventHandler handler);

        /// @brief Signals the thread to stop and joins it.
        void Stop();

        bool IsRunning() const;

    private:
        static void CALLBACK WinEventHookProc(
            HWINEVENTHOOK hook,
            DWORD event,
            HWND hwnd,
            LONG object_id,
            LONG child_id,
            DWORD event_thread_id,
            DWORD event_time_ms);

        /// @brief Thread body: installs hooks, pumps messages until stopped, unhooks.
        void RunHookThread();

        void HandleHookEvent(
            DWORD event,
            HWND hwnd,
            LONG object_id,
            LONG child_id);

        void Emit(EventKind kind, HWND hwnd) const;

    private:
        EventHandler handler_;
        std::thread thread_;
        HANDLE stop_event_ = nullptr;
    };
}
