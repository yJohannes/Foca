#include "pch.h"
#include "ControlWindow.h"

#include <utility>

#include "Core/Log.h"


namespace Foca::Overlay
{
    ControlWindow::~ControlWindow()
    {
        Destroy();
    }

    bool ControlWindow::Create(HINSTANCE instance, Callbacks callbacks)
    {
        callbacks_ = std::move(callbacks);

        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = &ControlWindow::WindowProc;
        wc.hInstance = instance;
        wc.lpszClassName = class_name_;

        if (!::RegisterClassExW(&wc) && ::GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
        {
            FOCA_LOG_CRITICAL(
                "Failed to register the control window class. Error code: {}",
                ::GetLastError());
            return false;
        }

        // Not a message-only window (HWND_MESSAGE): those don't get WM_DISPLAYCHANGE, and
        // can't be found by programs that ask Foca to close, such as an installer.
        hwnd_ = ::CreateWindowExW(
            WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
            class_name_,
            L"Foca.Overlay.Control",
            WS_POPUP,
            0, 0, 0, 0,
            nullptr, nullptr, instance,
            this); // recovered in WindowProc via WM_NCCREATE's CREATESTRUCT

        if (!hwnd_)
        {
            FOCA_LOG_CRITICAL(
                "Failed to create the control window. Error code: {}",
                ::GetLastError());
            return false;
        }

        return true;
    }

    void ControlWindow::Destroy()
    {
        if (hwnd_)
            ::DestroyWindow(hwnd_);
    }

    LRESULT CALLBACK ControlWindow::WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
    {
        ControlWindow* self = nullptr;

        if (msg == WM_NCCREATE)
        {
            auto cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
            self = static_cast<ControlWindow*>(cs->lpCreateParams);
            ::SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        }
        else
        {
            self = reinterpret_cast<ControlWindow*>(::GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        }

        if (self)
            return self->HandleMessage(hwnd, msg, wParam, lParam);

        return ::DefWindowProcW(hwnd, msg, wParam, lParam);
    }

    LRESULT ControlWindow::HandleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
    {
        switch (msg)
        {
        case WM_DESTROY:
            FOCA_LOG_INFO("WM_DESTROY");

            for (const int id : registered_hotkeys_)
                ::UnregisterHotKey(hwnd, id);
            registered_hotkeys_.clear();

            if (callbacks_.on_close)
                callbacks_.on_close();

            ::PostQuitMessage(0);
            return 0;

        case WM_NCDESTROY: // Apparently guarantees you never retain a stale HWND.
            hwnd_ = nullptr;
            return 0;

        case WM_HOTKEY:
            FOCA_LOG_INFO("WM_HOTKEY");
            if (callbacks_.on_hotkey)
                callbacks_.on_hotkey(static_cast<int>(wParam));
            return 0;

        case WM_UPDATE_REQUESTED:
            if (callbacks_.on_update)
                callbacks_.on_update();
            return 0;

        case WM_DISPLAYCHANGE:
            FOCA_LOG_INFO("WM_DISPLAYCHANGE");
            if (callbacks_.on_screens_changed)
                callbacks_.on_screens_changed();
            return 0;
        }

        return ::DefWindowProcW(hwnd, msg, wParam, lParam);
    }

    void ControlWindow::SetHotkey(
        int id,
        const std::optional<Foca::Settings::Hotkey>& hotkey,
        std::string_view name)
    {
        if (!hwnd_)
            return;

        if (registered_hotkeys_.erase(id) && !::UnregisterHotKey(hwnd_, id))
            FOCA_LOG_WARN("Failed to unregister {} hotkey. Error: {}", name, ::GetLastError());

        if (!hotkey)
            return;

        const auto [mods, vk] = ParseHotkeyWin(*hotkey);

        if (::RegisterHotKey(hwnd_, id, mods | MOD_NOREPEAT, vk))
        {
            registered_hotkeys_.insert(id);

            FOCA_LOG_INFO(
                "Registered {} hotkey: {}",
                name,
                Foca::Settings::GetHotkeyString(*hotkey));
            return;
        }

        const auto error = ::GetLastError();

        FOCA_LOG_WARN(
            "Failed to register {} hotkey '{}'. Error: {}",
            name,
            Foca::Settings::GetHotkeyString(*hotkey),
            Foca::Core::Log::HrToString(error));
    }

    bool ControlWindow::RequestClose() const
    {
        return Post(WM_CLOSE);
    }

    bool ControlWindow::RequestUpdate() const
    {
        return Post(WM_UPDATE_REQUESTED);
    }

    bool ControlWindow::Post(UINT msg) const
    {
        // Posting to a null window would post to the calling thread instead.
        const HWND hwnd = hwnd_;
        return hwnd && ::PostMessageW(hwnd, msg, 0, 0);
    }
}
