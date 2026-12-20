#include "pch.h"
#include "Win32EventSource.h"

#include "Core/Log.h"


namespace
{
    /*
     * WinEvent hooks installed with WINEVENT_OUTOFCONTEXT are delivered on
     * the thread that installed them. Since WinEventHookProc carries no
     * user data, the hook thread publishes its source here so the callback
     * can find it.
     */
    thread_local Foca::Windowing::WinEventSource* active_source = nullptr;

    struct ActiveSourceScope
    {
        explicit ActiveSourceScope(Foca::Windowing::WinEventSource* source)
        {
            active_source = source;
        }

        ~ActiveSourceScope()
        {
            active_source = nullptr;
        }
    };
}


namespace Foca::Windowing
{
    WinEventSource::WinEventSource()
    {
        stop_event_ = ::CreateEventW(
            nullptr,
            TRUE,
            FALSE,
            nullptr
        );
    }

    WinEventSource::~WinEventSource()
    {
        Stop();

        if (stop_event_)
        {
            ::CloseHandle(stop_event_);
            stop_event_ = nullptr;
        }
    }

    void WinEventSource::Start(EventHandler handler)
    {
        if (thread_.joinable())
            return;

        if (!stop_event_)
            return;

        handler_ = std::move(handler);

        ::ResetEvent(stop_event_);

        thread_ = std::thread([this]() { RunHookThread(); });
    }

    void WinEventSource::Stop()
    {
        if (!thread_.joinable())
            return;

        ::SetEvent(stop_event_);

        thread_.join();
    }

    bool WinEventSource::IsRunning() const
    {
        return thread_.joinable();
    }

    void WinEventSource::RunHookThread()
    {
        const ActiveSourceScope active_scope(this);

        // Maybe even include EVENT_OBJECT_REORDER.
        HWINEVENTHOOK object_event_hook = ::SetWinEventHook(
            EVENT_OBJECT_CREATE, EVENT_OBJECT_HIDE,
            nullptr,
            &WinEventSource::WinEventHookProc,
            0, 0,
            WINEVENT_OUTOFCONTEXT);

        if (!object_event_hook)
            return;

        HWINEVENTHOOK foreground_event_hook = ::SetWinEventHook(
            EVENT_SYSTEM_FOREGROUND,
            EVENT_SYSTEM_FOREGROUND,
            nullptr,
            &WinEventSource::WinEventHookProc,
            0,
            0,
            WINEVENT_OUTOFCONTEXT
        );

        if (!foreground_event_hook)
        {
            ::UnhookWinEvent(object_event_hook);
            return;
        }

        HWINEVENTHOOK minimize_event_hook = ::SetWinEventHook(
            EVENT_SYSTEM_MINIMIZESTART,
            EVENT_SYSTEM_MINIMIZEEND,
            nullptr,
            &WinEventSource::WinEventHookProc,
            0,
            0,
            WINEVENT_OUTOFCONTEXT
        );

        if (!minimize_event_hook)
        {
            ::UnhookWinEvent(foreground_event_hook);
            ::UnhookWinEvent(object_event_hook);
            return;
        }

        HWINEVENTHOOK move_event_hook = ::SetWinEventHook(
            EVENT_SYSTEM_MOVESIZEEND,
            EVENT_SYSTEM_MOVESIZEEND,
            nullptr,
            &WinEventSource::WinEventHookProc,
            0,
            0,
            WINEVENT_OUTOFCONTEXT
        );

        if (!move_event_hook)
        {
            ::UnhookWinEvent(minimize_event_hook);
            ::UnhookWinEvent(foreground_event_hook);
            ::UnhookWinEvent(object_event_hook);
            return;
        }

        // Monitoring remains asynchronous from here onward.
        for (;;)
        {
            // Sleeps until a window event arrives or Stop() is called.
            const DWORD result = ::MsgWaitForMultipleObjectsEx(
                1,
                &stop_event_,
                INFINITE,
                QS_ALLINPUT,
                MWMO_INPUTAVAILABLE);

            if (result == WAIT_OBJECT_0)
                break;

            if (result == WAIT_FAILED)
            {
                FOCA_LOG_ERROR("Waiting for window events failed: {}", ::GetLastError());
                break;
            }

            // PeekMessage also calls WinEventHookProc for the events that have arrived.
            MSG msg{};

            while (::PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
            {
                /*
                 * WM_QUIT is not expected to be used for stopping
                 * this source, but don't accidentally dispatch it
                 * as an ordinary message.
                 */
                if (msg.message == WM_QUIT)
                    continue;

                ::TranslateMessage(&msg);
                ::DispatchMessageW(&msg);
            }
        }

        ::UnhookWinEvent(move_event_hook);
        ::UnhookWinEvent(minimize_event_hook);
        ::UnhookWinEvent(foreground_event_hook);
        ::UnhookWinEvent(object_event_hook);
    }

    void CALLBACK WinEventSource::WinEventHookProc(
        HWINEVENTHOOK /*hook*/,
        DWORD event,
        HWND hwnd,
        LONG object_id,
        LONG child_id,
        DWORD /*event_thread_id*/,
        DWORD /*event_time_ms*/)
    {
        if (!active_source)
            return;

        active_source->HandleHookEvent(event, hwnd, object_id, child_id);
    }

    void WinEventSource::HandleHookEvent(
        DWORD event,
        HWND hwnd,
        LONG object_id,
        LONG child_id)
    {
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
                Emit(EventKind::ForegroundChanged, hwnd);

            return;
        }

        if (event == EVENT_SYSTEM_MINIMIZESTART || event == EVENT_SYSTEM_MINIMIZEEND)
        {
            if (hwnd)
            {
                Emit(
                    event == EVENT_SYSTEM_MINIMIZESTART
                        ? EventKind::MinimizeStarted
                        : EventKind::MinimizeEnded,
                    hwnd);
            }

            return;
        }

        if (event == EVENT_SYSTEM_MOVESIZEEND)
        {
            if (hwnd)
                Emit(EventKind::MoveEnded, hwnd);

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

        switch (event)
        {
        //case EVENT_OBJECT_CREATE: // Don't forward yet
        case EVENT_OBJECT_SHOW:
            /*
             * CREATE can happen while the window is still invisible.
             *
             * SHOW gives us another opportunity to see the window once
             * it becomes visible.
             */
            Emit(EventKind::WindowShown, hwnd);
            break;

        case EVENT_OBJECT_HIDE:
            Emit(EventKind::WindowHidden, hwnd);
            break;

        case EVENT_OBJECT_DESTROY:
            Emit(EventKind::WindowDestroyed, hwnd);
            break;

        default:
            break;
        }
    }

    void WinEventSource::Emit(EventKind kind, HWND hwnd) const
    {
        if (handler_)
            handler_(Event{ kind, hwnd });
    }
}
