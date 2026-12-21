#include "pch.h"

#include "TrayIcon.h"

#include <windowsx.h>
#include <strsafe.h>
#include <future>

namespace Foca
{

    namespace {

    constexpr UINT    WM_TRAYICON  = WM_APP + 1;
    constexpr UINT    tray_uid     = 1;
    constexpr UINT    first_cmd_id = 1000;
    constexpr wchar_t wnd_class[]  = L"FocaOverlayTrayWindow";

    // ---------------------------------------------------------------------------
    // Dark mode for Win32 popup menus (undocumented uxtheme ordinals; fails soft).
    //   135 = SetPreferredAppMode(int)   (1 = AllowDark: follow system app theme)
    //         (on 1809 it is AllowDarkModeForApp(BOOL); passing 1 works for both)
    //   136 = FlushMenuThemes()
    // ---------------------------------------------------------------------------
    void ApplyMenuTheme()
    {
        using SetPreferredAppModeFn = int  (WINAPI*)(int);
        using FlushMenuThemesFn     = void (WINAPI*)();

        static HMODULE uxtheme = ::LoadLibraryExW(L"uxtheme.dll", nullptr,
                                                LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!uxtheme) return;

        static auto set_mode = reinterpret_cast<SetPreferredAppModeFn>(
            ::GetProcAddress(uxtheme, MAKEINTRESOURCEA(135)));
        static auto flush = reinterpret_cast<FlushMenuThemesFn>(
            ::GetProcAddress(uxtheme, MAKEINTRESOURCEA(136)));

        if (set_mode) set_mode(1 /* AllowDark */);
        if (flush)   flush();
    }

    } // namespace

    TrayIcon::TrayIcon() = default;

    TrayIcon::~TrayIcon() { Stop(); }

    TrayIcon& TrayIcon::SetIcon(HICON icon)            { icon_ = icon; return *this; }
    TrayIcon& TrayIcon::SetTooltip(std::wstring tip)   { tooltip_ = std::move(tip); return *this; }
    TrayIcon& TrayIcon::SetDefaultAction(Action a)     { default_action_ = std::move(a); return *this; }

    TrayIcon& TrayIcon::AddItem(std::wstring text, Action action)
    {
        items_.push_back({ std::move(text), std::move(action), false });
        return *this;
    }

    TrayIcon& TrayIcon::AddSeparator()
    {
        items_.push_back({ {}, {}, true });
        return *this;
    }

    bool TrayIcon::Start()
    {
        if (running_.exchange(true)) return true;

        std::promise<bool> ready;
        auto future = ready.get_future();

        thread_ = std::thread([this, &ready] { ThreadMain(&ready); });

        const bool ok = future.get();
        if (!ok) {
            thread_.join();
            running_ = false;
        }
        return ok;
    }

    void TrayIcon::Stop()
    {
        if (!running_.exchange(false)) return;

        if (hwnd_) ::PostMessageW(hwnd_, WM_CLOSE, 0, 0);

        if (thread_.joinable()) {
            if (std::this_thread::get_id() == thread_.get_id()) {
                // Called from a menu callback: can't join ourselves.
                // The window is closing; detach and let it finish.
                thread_.detach();
            } else {
                thread_.join();
            }
        }
    }

    void TrayIcon::ThreadMain(void* ready_promise)
    {
        auto& ready = *static_cast<std::promise<bool>*>(ready_promise);

        ApplyMenuTheme();
        taskbar_created_msg_ = ::RegisterWindowMessageW(L"TaskbarCreated");

        HINSTANCE instance = ::GetModuleHandleW(nullptr);

        WNDCLASSEXW wc{ sizeof(wc) };
        wc.lpfnWndProc   = &TrayIcon::WindowProc;
        wc.hInstance     = instance;
        wc.lpszClassName = wnd_class;
        ::RegisterClassExW(&wc); // OK if it already exists

        // Hidden *top-level* window (not HWND_MESSAGE) so we receive broadcasts
        // such as TaskbarCreated and WM_SETTINGCHANGE.
        hwnd_ = ::CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, wnd_class, L"Foca Tray",
                                WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, instance, this);

        if (!hwnd_ || !AddIcon()) {
            if (hwnd_) ::DestroyWindow(hwnd_);
            hwnd_ = nullptr;
            ready.set_value(false);
            return;
        }

        ready.set_value(true);

        MSG msg;
        while (::GetMessageW(&msg, nullptr, 0, 0) > 0) {
            ::TranslateMessage(&msg);
            ::DispatchMessageW(&msg);
        }

        ::UnregisterClassW(wnd_class, instance);
    }

    bool TrayIcon::AddIcon()
    {
        NOTIFYICONDATAW nid{ sizeof(nid) };
        nid.hWnd             = hwnd_;
        nid.uID              = tray_uid;
        nid.uFlags           = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
        nid.uCallbackMessage = WM_TRAYICON;
        nid.hIcon            = icon_ ? icon_ : ::LoadIconW(nullptr, IDI_APPLICATION);
        ::StringCchCopyW(nid.szTip, ARRAYSIZE(nid.szTip), tooltip_.c_str());

        if (!::Shell_NotifyIconW(NIM_ADD, &nid)) return false;

        nid.uVersion = NOTIFYICON_VERSION_4;
        ::Shell_NotifyIconW(NIM_SETVERSION, &nid);
        return true;
    }

    void TrayIcon::RemoveIcon()
    {
        NOTIFYICONDATAW nid{ sizeof(nid) };
        nid.hWnd = hwnd_;
        nid.uID  = tray_uid;
        ::Shell_NotifyIconW(NIM_DELETE, &nid);
    }

    void TrayIcon::ShowMenu(POINT anchor)
    {
        if (menu_open_ || items_.empty()) return;
        menu_open_ = true;

        HMENU menu = ::CreatePopupMenu();
        for (size_t i = 0; i < items_.size(); ++i) {
            if (items_[i].separator)
                ::AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
            else
                ::AppendMenuW(menu, MF_STRING, first_cmd_id + static_cast<UINT>(i),
                            items_[i].text.c_str());
        }

        // Required so the menu dismisses when the user clicks elsewhere.
        ::SetForegroundWindow(hwnd_);

        UINT flags = TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_BOTTOMALIGN |
                    (::GetSystemMetrics(SM_MENUDROPALIGNMENT) ? TPM_RIGHTALIGN : TPM_LEFTALIGN);

        const UINT cmd = static_cast<UINT>(
            ::TrackPopupMenuEx(menu, flags, anchor.x, anchor.y, hwnd_, nullptr));

        ::PostMessageW(hwnd_, WM_NULL, 0, 0); // classic tray-menu focus fix
        ::DestroyMenu(menu);
        menu_open_ = false;

        if (cmd >= first_cmd_id) {
            const size_t idx = cmd - first_cmd_id;
            if (idx < items_.size() && items_[idx].action)
                items_[idx].action();
        }
    }

    LRESULT CALLBACK TrayIcon::WindowProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam)
    {
        if (msg == WM_NCCREATE) {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lparam);
            ::SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        }
        auto* self = reinterpret_cast<TrayIcon*>(::GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        return self ? self->HandleMessage(hwnd, msg, wparam, lparam) : ::DefWindowProcW(hwnd, msg, wparam, lparam);
    }

    LRESULT TrayIcon::HandleMessage(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam)
    {
        // Explorer restarted: the icon is gone, add it again.
        if (taskbar_created_msg_ && msg == taskbar_created_msg_) {
            AddIcon();
            return 0;
        }

        switch (msg) {
        case WM_TRAYICON:
            switch (LOWORD(lparam)) {
            case WM_CONTEXTMENU: { // right click or Shift+F10 / menu key
                POINT pt{ GET_X_LPARAM(static_cast<LPARAM>(wparam)),
                        GET_Y_LPARAM(static_cast<LPARAM>(wparam)) };
                ShowMenu(pt);
                break;
            }
            case NIN_SELECT:
            case NIN_KEYSELECT:
                if (default_action_) default_action_();
                break;
            }
            return 0;

        case WM_SETTINGCHANGE:
            // User switched light/dark mode -> refresh menu theme.
            if (lparam && ::lstrcmpW(reinterpret_cast<LPCWSTR>(lparam), L"ImmersiveColorSet") == 0)
                ApplyMenuTheme();
            return 0;

        case WM_CLOSE:
            ::DestroyWindow(hwnd);
            return 0;

        case WM_DESTROY:
            RemoveIcon();
            ::PostQuitMessage(0);
            return 0;
        }
        return ::DefWindowProcW(hwnd, msg, wparam, lparam);
    }
}
