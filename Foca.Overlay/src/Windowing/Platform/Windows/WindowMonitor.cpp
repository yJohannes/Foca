#include "pch.h"
#include "Foca.Windowing/Platform/Windows/WindowMonitor.h"

#include <dwmapi.h>
#include <unordered_map>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "dwmapi.lib")

namespace
{
    std::mutex hookMutex;
    std::unordered_map<HWINEVENTHOOK,
        Foca::Windowing::Platform::Windows::WindowMonitor*> hooks;
}

namespace Foca::Windowing::Platform::Windows
{
    WindowMonitor::WindowMonitor()
    {
        m_stopEvent = CreateEventW(
            nullptr,
            TRUE,
            FALSE,
            nullptr
        );
    }

    WindowMonitor::~WindowMonitor()
    {
        Stop();

        if (m_stopEvent)
            CloseHandle(m_stopEvent);
    }

    void WindowMonitor::Start()
    {
        if (m_thread.joinable())
            return;

        ResetEvent(m_stopEvent);

        m_thread = std::thread([this]()
            {
                // Get the initial state.
                EnumWindows(
                    [](HWND hWnd, LPARAM param) -> BOOL
                    {
                        auto* monitor =
                            reinterpret_cast<WindowMonitor*>(param);

                        monitor->AddWindow(hWnd);
                        return TRUE;
                    },
                    reinterpret_cast<LPARAM>(this)
                );

                // Listen for window creation/destruction.
                m_hook = SetWinEventHook(
                    EVENT_OBJECT_CREATE,
                    EVENT_OBJECT_DESTROY,
                    nullptr,
                    &WindowMonitor::WinEventProc,
                    0,
                    0,
                    WINEVENT_OUTOFCONTEXT
                );

                if (!m_hook)
                    return;

                {
                    std::lock_guard lock(hookMutex);
                    hooks[m_hook] = this;
                }

                MSG msg{};

                while (WaitForSingleObject(
                    m_stopEvent,
                    0) == WAIT_TIMEOUT)
                {
                    while (PeekMessageW(
                        &msg,
                        nullptr,
                        0,
                        0,
                        PM_REMOVE))
                    {
                        TranslateMessage(&msg);
                        DispatchMessageW(&msg);
                    }

                    Sleep(10);
                }

                {
                    std::lock_guard lock(hookMutex);
                    hooks.erase(m_hook);
                }

                UnhookWinEvent(m_hook);
                m_hook = nullptr;
            });
    }

    void WindowMonitor::Stop()
    {
        if (!m_thread.joinable())
            return;

        SetEvent(m_stopEvent);

        m_thread.join();
    }

    void CALLBACK WindowMonitor::WinEventProc(
        HWINEVENTHOOK hook,
        DWORD event,
        HWND hWnd,
        LONG idObject,
        LONG idChild,
        DWORD /*eventThread*/,
        DWORD /*eventTime*/)
    {
        if (idObject != OBJID_WINDOW ||
            idChild != CHILDID_SELF)
        {
            return;
        }

        WindowMonitor* monitor = nullptr;

        {
            std::lock_guard lock(hookMutex);

            auto it = hooks.find(hook);

            if (it != hooks.end())
                monitor = it->second;
        }

        if (monitor)
            monitor->HandleEvent(event, hWnd);
    }

    void WindowMonitor::HandleEvent(
        DWORD event,
        HWND hWnd)
    {
        switch (event)
        {
        case EVENT_OBJECT_CREATE:
            AddWindow(hWnd);
            break;

        case EVENT_OBJECT_DESTROY:
            RemoveWindow(hWnd);
            break;
        }
    }

    void WindowMonitor::AddWindow(HWND hWnd)
    {
        if (!IsUserWindow(hWnd))
            return;

        Window window = GetWindowInfo(hWnd);

        std::lock_guard lock(m_mutex);

        m_windows[hWnd] = std::move(window);
    }

    void WindowMonitor::RemoveWindow(HWND hWnd)
    {
        std::lock_guard lock(m_mutex);

        m_windows.erase(hWnd);
    }

    std::vector<WindowMonitor::Window>
        WindowMonitor::GetWindows() const
    {
        std::lock_guard lock(m_mutex);

        std::vector<Window> result;
        result.reserve(m_windows.size());

        for (const auto& [hWnd, window] : m_windows)
            result.push_back(window);

        return result;
    }

    bool WindowMonitor::IsUserWindow(HWND hWnd)
    {
        if (!IsWindow(hWnd))
            return false;

        if (!IsWindowVisible(hWnd))
            return false;

        // Don't include child windows.
        if (GetWindowLongPtrW(hWnd, GWL_STYLE) & WS_CHILD)
            return false;

        // Don't include tool windows.
        if (GetWindowLongPtrW(hWnd, GWL_EXSTYLE) & WS_EX_TOOLWINDOW)
            return false;

        // Don't include owned popup/helper windows.
        if (GetWindow(hWnd, GW_OWNER))
            return false;

        // Don't include DWM-cloaked windows.
        DWORD cloaked = 0;

        if (SUCCEEDED(DwmGetWindowAttribute(
            hWnd,
            DWMWA_CLOAKED,
            &cloaked,
            sizeof(cloaked))))
        {
            if (cloaked)
                return false;
        }

        return true;
    }

    WindowMonitor::Window WindowMonitor::GetWindowInfo(HWND hWnd)
    {
        Window window{};
        window.hWnd = hWnd;

        GetWindowThreadProcessId(
            hWnd,
            &window.processId
        );

        int length = GetWindowTextLengthW(hWnd);

        if (length > 0)
        {
            window.title.resize(length);

            GetWindowTextW(
                hWnd,
                window.title.data(),
                length + 1
            );
        }

        return window;
    }
}