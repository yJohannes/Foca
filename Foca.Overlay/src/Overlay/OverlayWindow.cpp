#include "pch.h"
#include "OverlayWindow.h"

#include <format>

#include "Core/Log.h"
#include "Core/Paths.h"
#include "Backdrop/Backdrop.h"
#include "Theme/SystemTheme.h"
#include "Settings/SettingsManager.h"
#include "Settings/SettingsSync.h"

#pragma comment(lib, "Shell32.lib")


namespace Foca::Overlay
{
    OverlayWindow::OverlayWindow()
        : m_settingsPath(Foca::Core::Paths::GetSettingsFile())
        , m_settings()
        , m_wm()
    {

        try
        {
            FOCA_LOG_INFO("Loading settings...");
            m_settings = Foca::Settings::SettingsManager::Load(m_settingsPath);
            FOCA_LOG_INFO("Loaded settings.");
        }
        catch (const std::exception& e)
        {
            FOCA_LOG_CRITICAL("{}", e.what());
        }
    }

    OverlayWindow::~OverlayWindow()
    {}

    bool OverlayWindow::Create(HINSTANCE hInstance)
    {

        m_hInstance = hInstance;

        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = &OverlayWindow::StaticWndProc;
        wc.hInstance = hInstance;
        wc.hCursor = ::LoadCursorW(nullptr, IDC_ARROW);
        wc.hbrBackground = nullptr; // no opaque brush — would hide the acrylic
        wc.lpszClassName = kClassName;
        
        if (!::RegisterClassExW(&wc))
        {
            FOCA_LOG_CRITICAL(
                "Failed to register window class. Error code: {}",
                ::GetLastError());
            return false;
        }

        // WS_EX_TOOLWINDOW: hidden from the taskbar and Alt+Tab
        // WS_EX_TOPMOST: stays above other windows
        // WS_EX_LAYERED: required for SetLayeredWindowAttributes
        DWORD exStyle = WS_EX_LAYERED
            | WS_EX_NOACTIVATE; // 
        if (m_settings.overlay.clickThrough)
            exStyle |= WS_EX_TRANSPARENT;

        RECT rect = ComputeOverlayRect();

        m_hWnd = ::CreateWindowExW(
            exStyle,
            kClassName,
            L"Foca.Overlay",
            WS_POPUP, // borderless: this is a fullscreen overlay, not a normal app window
            rect.left, rect.top,
            rect.right - rect.left, rect.bottom - rect.top,
            nullptr, nullptr, hInstance,
            this); // recovered in StaticWndProc via WM_NCCREATE's CREATESTRUCT

        if (!m_hWnd)
        {
            FOCA_LOG_CRITICAL(
                "Failed to create overlay window. Error code: {}",
                ::GetLastError());
            return false;
        }

        m_wm.Initialize(m_hWnd);


        if (!CreateTrayIcon())
            FOCA_LOG_ERROR("Failed to create system tray icon.");

        ApplySettings(); 
        Show(); // Must be applied after applying settings.

        return true;
    }

    int OverlayWindow::RunMessageLoop()
    {
        MSG msg;
        while (::GetMessageW(&msg, nullptr, 0, 0))
        {
            ::TranslateMessage(&msg);
            ::DispatchMessageW(&msg);
        }
        return static_cast<int>(msg.wParam);
    }

    std::string OverlayWindow::HandlePipeMessage(const std::string& message)
    {
        if (message == "PING")
            return "PONG";
        else if (message == "CLOSE")
        {
            if (!::PostMessageW(m_hWnd, WM_CLOSE, 0, 0))
            {
                FOCA_LOG_ERROR("Failed to post WM_CLOSE.");
                return "OK"; // TODO?
            }

            return "OK";
        }

        auto patch = Foca::Settings::SettingsSync::Parse(message);
        Foca::Settings::SettingsSync::Apply(m_settings, patch);

        if (patch.overlay)
        {
            const auto& overlay = *patch.overlay;

            if (overlay.overlayOpacity)
                ApplyLayeredAttributes();

            if (overlay.backdropMaterial ||
                overlay.theme ||
                overlay.acrylicOpacity)
                Backdrop::Apply(m_hWnd, m_settings);

            if (overlay.darkModeColor ||
                overlay.lightModeColor)
            {
                Backdrop::Apply(m_hWnd, m_settings); // test this hasnt applied
                TriggerRedraw();
            }

            if (overlay.clickThrough)
                SetClickThrough(m_settings.overlay.clickThrough);
        }

        if (patch.system)
        {
            const auto& system = *patch.system;

            if (system.hotkeys)
            {
                const auto& hotkeys = *system.hotkeys;

                if (hotkeys.quit ||
                    hotkeys.toggleClickThrough ||
                    hotkeys.toggleOverlay)
                {
                    ::PostMessageW(m_hWnd, WM_HOTKEY_CHANGED, 0, 0);
                }
            }
        }

        return "OK";
    }

    LRESULT CALLBACK OverlayWindow::StaticWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
    {
        OverlayWindow* self = nullptr;

        if (msg == WM_NCCREATE)
        {
            auto cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
            self = static_cast<OverlayWindow*>(cs->lpCreateParams);
            ::SetWindowLongPtrW(hWnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        }
        else
        {
            self = reinterpret_cast<OverlayWindow*>(::GetWindowLongPtrW(hWnd, GWLP_USERDATA));
        }

        if (self)
            return self->HandleMessage(hWnd, msg, wParam, lParam);

        return ::DefWindowProcW(hWnd, msg, wParam, lParam);
    }

    LRESULT OverlayWindow::HandleMessage(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
    {
        switch (msg)
        {
        case WM_CREATE:
            ApplySettings();
            return 0;

        case WM_DESTROY:
            FOCA_LOG_INFO("WM_DESTROY");
            UnregisterHotkeys();

            ::PostQuitMessage(0);
            return 0;

        case WM_NCDESTROY: // Apparently guarantees you never retain a stale HWND.
            m_hWnd = nullptr;
            return 0;

        case WM_HOTKEY:
            FOCA_LOG_INFO("WM_HOTKEY");
            if (wParam == kCloseHotkeyId)
                ::DestroyWindow(hWnd);
            else if (wParam == kToggleOverlayHotkeyId)
                ::ShowWindow(m_hWnd, !::IsWindowVisible(m_hWnd));
            else if (wParam == kJoinPrevHotkeyId)
                m_wm.JoinPreviousWindow();
            else if (wParam == kPopWindowHotkeyId)
                m_wm.PopCurrentWindow();

            return 0;

        case WM_HOTKEY_CHANGED:
            RegisterHotkeys();
            return 0;

        case WM_SETTINGCHANGE: // React live if the user flips Windows between light/dark mode.
        {
            auto setting = reinterpret_cast<LPCWSTR>(lParam);

            if (setting
                && ::lstrcmpiW(setting, L"ImmersiveColorSet") == 0
                && m_settings.overlay.theme == Foca::Theme::Mode::System)
            {
                Backdrop::Apply(hWnd, m_settings);
            }

            return 0;
        }

        case WM_PAINT:
        {
            FOCA_LOG_INFO("WM_PAINT received. Backdrop material: {}", static_cast<int>(m_settings.overlay.backdropMaterial));

            if (m_settings.overlay.backdropMaterial == Foca::Backdrop::Material::Acrylic)
            {
                PAINTSTRUCT ps; // Acrylic is drawn by the accent policy; no GDI painting needed.
                ::BeginPaint(hWnd, &ps);
                ::EndPaint(hWnd, &ps);
                return 0;
            }

            bool darkMode =
                m_settings.overlay.theme == Foca::Theme::Mode::Dark ||
                m_settings.overlay.theme == Foca::Theme::Mode::System && Foca::Theme::SystemTheme::PrefersDarkMode();

            COLORREF tint = darkMode
                ? Foca::Settings::ParseHexColor(m_settings.overlay.darkModeColor)
                : Foca::Settings::ParseHexColor(m_settings.overlay.lightModeColor);

            PAINTSTRUCT ps;
            HDC hdc = ::BeginPaint(hWnd, &ps);

            HBRUSH brush = ::CreateSolidBrush(tint);
            ::FillRect(hdc, &ps.rcPaint, brush);
            ::DeleteObject(brush);


#ifdef _DEBUG
            std::wstring s = L"";

            for (const Foca::Windowing::LayerId id : m_wm.GetLayerIdsInZOrder())
            {
                s += std::format(L"Layer ID = {}\n", id);

                for (const HWND hWnd : m_wm.GetLayerWindowsInZOrder(id))
                {
                    const auto wi =
                        Foca::Windowing::WindowMonitor::GetWindowInfo(hWnd);

                    s += std::format(
                        L"  0x{:08X}  T: {:<40.40}  CN: {:<40.40}\n",
                        reinterpret_cast<std::uintptr_t>(wi.hWnd),
                        wi.title,
                        wi.className
                    );
                }

                s += L"\n";
            }

            std::wstring historyStr = L"";

            for (const auto hWnd : m_wm.GetWindowMonitor().GetFocusHistory())
            {
                const auto wi =
                    Foca::Windowing::WindowMonitor::GetWindowInfo(hWnd);

                historyStr += std::format(
                    L"0x{:08X}  T: {:<40.40}  CN: {:<40.40}\n",
                    reinterpret_cast<std::uintptr_t>(wi.hWnd),
                    wi.title,
                    wi.className
                );
            }

            m_textRenderer.Draw(
                hdc,
                10,
                10,
                L"Layers\n"
            );

            m_textRenderer.Draw(
                hdc,
                10,
                10+40,
                std::format(L"{}", s)
            );

            m_textRenderer.Draw(
                hdc,
                10+850,
                10,
                L"Focus History\n"
            );

            m_textRenderer.Draw(
                hdc,
                10+850,
                10+40,
                std::format(L"{}", historyStr)
            );



#endif
            ::EndPaint(hWnd, &ps);
            return 0;
        }

        case WM_ERASEBKGND:
            return 1; // // Let the accent policy paint the background instead of GDI.

        case WM_TRAYICON:

            if (lParam == WM_RBUTTONUP)
            {
                ShowTrayMenu();
            }

            if (lParam == WM_LBUTTONUP)
            {
                // optional:
                // toggle overlay visibility
            }

            break;

        // System tray
        case WM_COMMAND:

            switch (LOWORD(wParam))
            {
            case 100:
                // Settings
                break;

            case 101:
                Foca::Core::Paths::OpenInExplorer(
                    Foca::Core::Paths::GetLogDirectory());
                
                break;

            case 102:
                if (!::PostMessage(m_hWnd, WM_CLOSE, 0, 0))
                    FOCA_LOG_ERROR("Failed to post WM_CLOSE.");
                
                break;
            }

            break;

        }

        return ::DefWindowProcW(hWnd, msg, wParam, lParam);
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

    bool OverlayWindow::CreateTrayIcon()
    {
        m_nid = {};

        m_nid.cbSize = sizeof(NOTIFYICONDATA);
        m_nid.hWnd = m_hWnd;
        m_nid.uID = 1;
        m_nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
        
        m_nid.uCallbackMessage = WM_TRAYICON;

        m_nid.hIcon = ::LoadIconW(
            nullptr,
            IDI_APPLICATION
        );

        ::wcscpy_s(
            m_nid.szTip,
            L"Foca"
        );

        return ::Shell_NotifyIconW(
            NIM_ADD,
            &m_nid
        );
    }

    void OverlayWindow::RemoveTrayIcon()
    {
        ::Shell_NotifyIconW(
            NIM_DELETE,
            &m_nid
        );
    }

    void OverlayWindow::ShowTrayMenu()
    {
        POINT pt;
        ::GetCursorPos(&pt);


        HMENU menu = ::CreatePopupMenu();

        ::AppendMenuW(
            menu,
            MF_STRING,
            100,
            L"Settings"
        );

        ::AppendMenuW(
            menu,
            MF_SEPARATOR,
            0,
            nullptr
        );

        ::AppendMenuW(
            menu,
            MF_STRING,
            101,
            L"View logs"
        );

        ::AppendMenuW(
            menu,
            MF_SEPARATOR,
            0,
            nullptr
        );
        
        ::AppendMenuW(
            menu,
            MF_STRING,
            102,
            L"Quit Foca"
        );

        
        ::SetForegroundWindow(m_hWnd); // Required so the menu closes correctly

        ::TrackPopupMenu(
            menu,
            TPM_RIGHTBUTTON,
            pt.x,
            pt.y,
            0,
            m_hWnd,
            nullptr
        );

        ::DestroyMenu(menu);
    }

    void OverlayWindow::Show() const
    {
        if (!m_hWnd)
            return;

        ::ShowWindow(m_hWnd, SW_SHOW);
        TriggerRedraw();
    }

    void OverlayWindow::Hide() const
    {
        if (!m_hWnd)
            return;

        ::ShowWindow(m_hWnd, SW_HIDE);
    }

    void OverlayWindow::TriggerRedraw() const
    {
        ::UpdateWindow(m_hWnd);
    }

    void OverlayWindow::ApplySettings() const
    {
        SetClickThrough(m_settings.overlay.clickThrough); // clickThrough

        Backdrop::Apply(m_hWnd, m_settings); // backdropMaterial, acrylicOpacity, overlayTheme, darkModeColor, lightModeColor, 

        ApplyLayeredAttributes(); // overlayOpacity

        ::PostMessageW(m_hWnd, WM_HOTKEY_CHANGED, 0, 0);

        TriggerRedraw();
    }

    bool OverlayWindow::RegisterHotkey(int id, const Foca::Settings::Hotkey& hotkey, std::string_view name) const
    {
        const auto [mods, vk] = ParseHotkeyWin(hotkey);

        if (::RegisterHotKey(
            m_hWnd,
            id,
            mods | MOD_NOREPEAT,
            vk))
        {
            FOCA_LOG_INFO(
                "Registered {} hotkey: {}",
                name,
                Foca::Settings::GetHotkeyString(hotkey));

            return true;
        }

        const auto error = ::GetLastError();

        FOCA_LOG_WARN(
            "Failed to register {} hotkey '{}'. Error: {}",
            name,
            Foca::Settings::GetHotkeyString(hotkey),
            Foca::Core::Log::HrToString(error));

        return false;
    }


    void OverlayWindow::RegisterHotkeys() const
    {
        UnregisterHotkeys();

        RegisterHotkey(
            kCloseHotkeyId,
            m_settings.system.hotkeys.quit,
            "quit");

        RegisterHotkey(
            kToggleOverlayHotkeyId,
            m_settings.system.hotkeys.toggleOverlay,
            "toggle overlay");

        RegisterHotkey(
            kJoinPrevHotkeyId,
            Foca::Settings::Hotkey
            {
                .ctrl = true,
                .shift = true,
                .alt = true,
                .key = 57,
            },
            "join previous layer");
     
        RegisterHotkey(
            kPopWindowHotkeyId,
            Foca::Settings::Hotkey
            {
                .ctrl = true,
                .shift = true,
                .alt = true,
                .key = 48,
            },
            "pop window");
    }

    void OverlayWindow::UnregisterHotkeys() const
    {
        if (!::UnregisterHotKey(m_hWnd, kCloseHotkeyId))
            FOCA_LOG_WARN("Failed to unregister quit hotkey.");

        if (!::UnregisterHotKey(m_hWnd, kToggleOverlayHotkeyId))
            FOCA_LOG_WARN("Failed to unregister toggle overlay hotkey.");

        if (!::UnregisterHotKey(m_hWnd, kJoinPrevHotkeyId))
            FOCA_LOG_WARN("Failed to unregister JoinPrev hotkey.");

        if (!::UnregisterHotKey(m_hWnd, kPopWindowHotkeyId))
            FOCA_LOG_WARN("Failed to unregister PopWindow hotkey.");
    }

    void OverlayWindow::SetClickThrough(bool enabled) const
    {
        if (!m_hWnd)
            return;

        LONG_PTR exStyle = ::GetWindowLongPtrW(m_hWnd, GWL_EXSTYLE);
        if (enabled)
            exStyle |= WS_EX_TRANSPARENT;
        else
            exStyle &= ~WS_EX_TRANSPARENT;
        ::SetWindowLongPtrW(m_hWnd, GWL_EXSTYLE, exStyle);
    }

    void OverlayWindow::ApplyLayeredAttributes() const
    {
        if (!m_hWnd)
            return;

        BYTE alpha = static_cast<BYTE>((m_settings.overlay.overlayOpacity * 255 + 50) / 100); // Round to nearest integer

        if (!::SetLayeredWindowAttributes(m_hWnd, 0, alpha, LWA_ALPHA))
        {
            FOCA_LOG_ERROR("Failed to SetLayeredWindowAttributes.");
        }
    }
}
