#include "pch.h"
#include "OverlayWindow.h"

#include <cmath>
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

    bool OverlayWindow::Create(HINSTANCE instance, const RECT& bounds, std::function<void()> on_close)
    {
        bounds_ = bounds;
        on_close_ = std::move(on_close);
        visible_ = false;
        fade_ = {};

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
        // WS_EX_NOACTIVATE: never takes the focus
        // WS_EX_TOOLWINDOW: never on the taskbar or in Alt+Tab. WS_EX_NOACTIVATE alone isn't
        // enough: Explorer can add the window when it rebuilds the taskbar, such as after sleep.
        const DWORD ex_style = WS_EX_LAYERED | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW;

        hwnd_ = ::CreateWindowExW(
            ex_style,
            class_name_,
            L"Foca.Overlay",
            WS_POPUP, // borderless: this is a fullscreen overlay, not a normal app window
            bounds.left, bounds.top,
            bounds.right - bounds.left, bounds.bottom - bounds.top,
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

    LRESULT CALLBACK OverlayWindow::WindowProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam)
    {
        OverlayWindow* self = nullptr;

        if (msg == WM_NCCREATE)
        {
            auto cs = reinterpret_cast<CREATESTRUCTW*>(lparam);
            self = static_cast<OverlayWindow*>(cs->lpCreateParams);
            ::SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        }
        else
        {
            self = reinterpret_cast<OverlayWindow*>(::GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        }

        if (self)
            return self->HandleMessage(hwnd, msg, wparam, lparam);

        return ::DefWindowProcW(hwnd, msg, wparam, lparam);
    }

    LRESULT OverlayWindow::HandleMessage(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam)
    {
        switch (msg)
        {
        case WM_CLOSE: // Foca never sends this. Task Manager, for example, can.
            if (on_close_)
                on_close_();
            return 0;

        case WM_NCDESTROY: // Apparently guarantees you never retain a stale HWND.
            hwnd_ = nullptr;
            return 0;

        // Windows moves windows by itself when a screen is disconnected or its scaling changes.
        // The overlay must stay where SetBounds() put it.
        case WM_WINDOWPOSCHANGING:
        {
            auto& position = *reinterpret_cast<WINDOWPOS*>(lparam);

            position.x = bounds_.left;
            position.y = bounds_.top;
            position.cx = bounds_.right - bounds_.left;
            position.cy = bounds_.bottom - bounds_.top;

            return 0;
        }

        case WM_SETTINGCHANGE: // React live if the user flips Windows between light/dark mode.
        {
            auto setting = reinterpret_cast<LPCWSTR>(lparam);

            if (setting
                && ::lstrcmpiW(setting, L"ImmersiveColorSet") == 0
                && appearance_.theme == Foca::Theme::Mode::System)
            {
                ApplyAppearance();
            }

            return 0;
        }

        case WM_TIMER:
            if (wparam == fade_timer_)
                ContinueFade();
            return 0;

        case WM_PAINT:
            Paint(hwnd);
            return 0;

        case WM_ERASEBKGND:
            return 1; // Let the accent policy paint the background instead of GDI.

        }

        return ::DefWindowProcW(hwnd, msg, wparam, lparam);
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

    void OverlayWindow::SetBounds(const RECT& bounds)
    {
        bounds_ = bounds;

        if (!hwnd_)
            return;

        ::SetWindowPos(
            hwnd_,
            nullptr,
            bounds.left, bounds.top,
            bounds.right - bounds.left, bounds.bottom - bounds.top,
            SWP_NOZORDER | SWP_NOACTIVATE);
    }

    void OverlayWindow::SetVisible(bool visible, bool animate)
    {
        if (!hwnd_ || visible == visible_)
            return;

        visible_ = visible;
        fade_.Start(visible, Fade::Clock::now());

        if (!animate)
            fade_.SkipToEnd();

        if (visible)
        {
            ApplyOpacity(); // first, or it would flash

            // Not ShowWindow(SW_SHOW): it would take the focus and cover the focused layer.
            // The z-order is kept up to date by WindowManager, also while the overlay is hidden.
            ::SetWindowPos(
                hwnd_,
                nullptr,
                0, 0, 0, 0,
                SWP_SHOWWINDOW | SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOMOVE | SWP_NOSIZE);

            ::UpdateWindow(hwnd_);
        }

        ::SetTimer(hwnd_, fade_timer_, USER_TIMER_MINIMUM, nullptr);
        ContinueFade();
    }

    void OverlayWindow::ContinueFade()
    {
        ApplyOpacity();

        if (!fade_.HasEnded(Fade::Clock::now()))
            return;

        ::KillTimer(hwnd_, fade_timer_);
        ApplyOpacity(); // it can have ended since the line above

        if (!visible_)
            ::ShowWindow(hwnd_, SW_HIDE);
    }

    void OverlayWindow::SetClickThrough(bool enabled) const
    {
        if (!hwnd_)
            return;

        LONG_PTR ex_style = ::GetWindowLongPtrW(hwnd_, GWL_EXSTYLE);
        if (enabled)
            ex_style |= WS_EX_TRANSPARENT;
        else
            ex_style &= ~WS_EX_TRANSPARENT;
        ::SetWindowLongPtrW(hwnd_, GWL_EXSTYLE, ex_style);
    }

    void OverlayWindow::SetAppearance(const Foca::Settings::OverlaySettings& settings)
    {
        appearance_ = settings;

        if (!hwnd_)
            return;

        ApplyAppearance();
        ::UpdateWindow(hwnd_);
    }

    void OverlayWindow::ApplyAppearance() const
    {
        Backdrop::Apply(hwnd_, appearance_);
        ApplyOpacity();
    }

    void OverlayWindow::ApplyOpacity() const
    {
        const double opacity = appearance_.overlay_opacity / 100.0 * fade_.GetLevel(Fade::Clock::now());

        ::SetLayeredWindowAttributes(hwnd_, 0, static_cast<BYTE>(std::lround(opacity * 255)), LWA_ALPHA);
    }
}
