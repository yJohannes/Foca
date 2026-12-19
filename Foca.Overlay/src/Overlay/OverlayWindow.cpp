#include "pch.h"
#include "OverlayWindow.h"

#include <utility>

#include "Core/Color.h"
#include "Core/Log.h"
#include "Theme/SystemTheme.h"
#include "Backdrop.h"


namespace Foca::Overlay
{
    OverlayWindow::~OverlayWindow()
    {
        Destroy();
    }

    bool OverlayWindow::Create(HINSTANCE instance, Callbacks callbacks)
    {
        callbacks_ = std::move(callbacks);

        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = &OverlayWindow::WindowProc;
        wc.hInstance = instance;
        wc.hCursor = ::LoadCursorW(nullptr, IDC_ARROW);
        wc.hbrBackground = nullptr; // no opaque brush: it would hide the acrylic
        wc.lpszClassName = class_name_;

        if (!::RegisterClassExW(&wc) && ::GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
        {
            FOCA_LOG_CRITICAL(
                "Failed to register window class. Error code: {}",
                ::GetLastError());
            return false;
        }

        // WS_EX_LAYERED: required for SetLayeredWindowAttributes
        // WS_EX_NOACTIVATE: never takes the focus, and isn't on the taskbar
        const DWORD exStyle = WS_EX_LAYERED | WS_EX_NOACTIVATE;

        const RECT rect = ComputeOverlayRect();

        hwnd_ = ::CreateWindowExW(
            exStyle,
            class_name_,
            L"Foca.Overlay",
            WS_POPUP, // borderless: this is a fullscreen overlay, not a normal app window
            rect.left, rect.top,
            rect.right - rect.left, rect.bottom - rect.top,
            nullptr, nullptr, instance,
            this); // recovered in WindowProc via WM_NCCREATE's CREATESTRUCT

        if (!hwnd_)
        {
            FOCA_LOG_CRITICAL(
                "Failed to create overlay window. Error code: {}",
                ::GetLastError());
            return false;
        }

        // Start below every window (but above the desktop), so nothing is covered
        // while no window is focused.
        ::SetWindowPos(
            hwnd_,
            HWND_BOTTOM,
            0, 0, 0, 0,
            SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE);

        return true;
    }

    void OverlayWindow::Destroy()
    {
        if (hwnd_)
            ::DestroyWindow(hwnd_);
    }

    LRESULT CALLBACK OverlayWindow::WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
    {
        OverlayWindow* self = nullptr;

        if (msg == WM_NCCREATE)
        {
            auto cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
            self = static_cast<OverlayWindow*>(cs->lpCreateParams);
            ::SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        }
        else
        {
            self = reinterpret_cast<OverlayWindow*>(::GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        }

        if (self)
            return self->HandleMessage(hwnd, msg, wParam, lParam);

        return ::DefWindowProcW(hwnd, msg, wParam, lParam);
    }

    LRESULT OverlayWindow::HandleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
    {
        switch (msg)
        {
        case WM_DESTROY:
            FOCA_LOG_INFO("WM_DESTROY");

            for (const int id : registered_hotkeys_)
                ::UnregisterHotKey(hwnd, id);
            registered_hotkeys_.clear();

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

        case WM_DISPLAYCHANGE: // The resolution, the rotation or the main display changed.
        {
            const RECT rect = ComputeOverlayRect();

            FOCA_LOG_INFO(
                "The display changed. Resizing the overlay to {}x{}.",
                rect.right - rect.left,
                rect.bottom - rect.top);

            ::SetWindowPos(
                hwnd,
                nullptr,
                rect.left, rect.top,
                rect.right - rect.left, rect.bottom - rect.top,
                SWP_NOZORDER | SWP_NOACTIVATE);

            return 0;
        }

        case WM_SETTINGCHANGE: // React live if the user flips Windows between light/dark mode.
        {
            auto setting = reinterpret_cast<LPCWSTR>(lParam);

            if (setting
                && ::lstrcmpiW(setting, L"ImmersiveColorSet") == 0
                && appearance_.theme == Foca::Theme::Mode::System)
            {
                Backdrop::Apply(hwnd, appearance_);
            }

            return 0;
        }

        case WM_PAINT:
            Paint(hwnd);
            return 0;

        case WM_ERASEBKGND:
            return 1; // Let the accent policy paint the background instead of GDI.

        }

        return ::DefWindowProcW(hwnd, msg, wParam, lParam);
    }

    void OverlayWindow::Paint(HWND hwnd) const
    {
        PAINTSTRUCT ps;
        HDC hdc = ::BeginPaint(hwnd, &ps);

        // Acrylic is drawn by the accent policy; no GDI painting needed.
        if (appearance_.backdrop_material != Foca::Backdrop::Material::Acrylic)
        {
            const bool dark_mode =
                appearance_.theme == Foca::Theme::Mode::Dark ||
                (appearance_.theme == Foca::Theme::Mode::System && Foca::Theme::SystemTheme::PrefersDarkMode());

            const COLORREF tint = Foca::Core::ParseHexColor(dark_mode
                ? appearance_.dark_mode_color
                : appearance_.light_mode_color).value_or(RGB(0, 0, 0));

            HBRUSH brush = ::CreateSolidBrush(tint);
            ::FillRect(hdc, &ps.rcPaint, brush);
            ::DeleteObject(brush);
        }

        ::EndPaint(hwnd, &ps);
    }

    RECT OverlayWindow::ComputeOverlayRect() const
    {
        // Primary monitor only, by default. For a fullscreen overlay that spans
        // every connected monitor, swap these four calls for SM_XVIRTUALSCREEN /
        // SM_YVIRTUALSCREEN / SM_CXVIRTUALSCREEN / SM_CYVIRTUALSCREEN instead.
        RECT rect{};
        rect.left = 0;
        rect.top = 0;
        rect.right = ::GetSystemMetrics(SM_CXSCREEN);
        rect.bottom = ::GetSystemMetrics(SM_CYSCREEN);
        return rect;
    }

    void OverlayWindow::SetVisible(bool visible) const
    {
        if (!hwnd_ || visible == (::IsWindowVisible(hwnd_) != FALSE))
            return;

        if (!visible)
        {
            ::ShowWindow(hwnd_, SW_HIDE);
            return;
        }

        // Not ShowWindow(SW_SHOW): it would take the focus and cover the focused layer.
        // The z-order is kept up to date by WindowManager, also while the overlay is hidden.
        ::SetWindowPos(
            hwnd_,
            nullptr,
            0, 0, 0, 0,
            SWP_SHOWWINDOW | SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOMOVE | SWP_NOSIZE);

        ::UpdateWindow(hwnd_);
    }

    void OverlayWindow::SetClickThrough(bool enabled) const
    {
        if (!hwnd_)
            return;

        LONG_PTR exStyle = ::GetWindowLongPtrW(hwnd_, GWL_EXSTYLE);
        if (enabled)
            exStyle |= WS_EX_TRANSPARENT;
        else
            exStyle &= ~WS_EX_TRANSPARENT;
        ::SetWindowLongPtrW(hwnd_, GWL_EXSTYLE, exStyle);
    }

    void OverlayWindow::SetAppearance(const Foca::Settings::OverlaySettings& settings)
    {
        appearance_ = settings;

        if (!hwnd_)
            return;

        Backdrop::Apply(hwnd_, appearance_);
        ::UpdateWindow(hwnd_);
    }

    void OverlayWindow::SetHotkey(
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

    bool OverlayWindow::RequestClose() const
    {
        return Post(WM_CLOSE);
    }

    bool OverlayWindow::RequestUpdate() const
    {
        return Post(WM_UPDATE_REQUESTED);
    }

    bool OverlayWindow::Post(UINT msg) const
    {
        // Posting to a null window would post to the calling thread instead.
        const HWND hwnd = hwnd_;
        return hwnd && ::PostMessageW(hwnd, msg, 0, 0);
    }
}
