#include "pch.h"
#include "OverlayWindow.h"

#include <format>

#include <imgui/imgui.h>

#include "Services.h"
#include "Core/Log.h"
#include "Core/Paths.h"
#include "Backdrop/Backdrop.h"
#include "Theme/SystemTheme.h"
#include "Settings/SettingsManager.h"
#include "Settings/SettingsSync.h"
#include "Windowing/Types.h"
#include "Windowing/ZOrderPlanner.h"

#pragma comment(lib, "Shell32.lib")


namespace Foca::Overlay
{
    OverlayWindow::OverlayWindow()
        : settings_path_(Foca::Core::Paths::GetSettingsFile())
        , settings_()
    {

        try
        {
            FOCA_LOG_INFO("Loading settings...");
            settings_ = Foca::Settings::SettingsManager::Load(settings_path_);
            FOCA_LOG_INFO("Loaded settings.");
        }
        catch (const std::exception& e)
        {
            FOCA_LOG_CRITICAL("{}", e.what());
        }
    }

    OverlayWindow::~OverlayWindow()
    {
    }

    bool OverlayWindow::Create(HINSTANCE hInstance)
    {

        hinstance_ = hInstance;

        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = &OverlayWindow::WindowProc;
        wc.hInstance = hInstance;
        wc.hCursor = ::LoadCursorW(nullptr, IDC_ARROW);
        wc.hbrBackground = nullptr; // no opaque brush — would hide the acrylic
        wc.lpszClassName = class_name_;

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
        if (settings_.overlay.clickThrough)
            exStyle |= WS_EX_TRANSPARENT;

        RECT rect = ComputeOverlayRect();

        hwnd_ = ::CreateWindowExW(
            exStyle,
            class_name_,
            L"Foca.Overlay",
            WS_POPUP, // borderless: this is a fullscreen overlay, not a normal app window
            rect.left, rect.top,
            rect.right - rect.left, rect.bottom - rect.top,
            nullptr, nullptr, hInstance,
            this); // recovered in WindowProc via WM_NCCREATE's CREATESTRUCT

        if (!hwnd_)
        {
            FOCA_LOG_CRITICAL(
                "Failed to create overlay window. Error code: {}",
                ::GetLastError());
            return false;
        }

        Services::Initialize(hwnd_);

        Services::WindowManager().SetLayersChangedCallback(
            [this]()
            {
                PublishLayers();
            }
        );

        const auto select_path = Foca::Core::Paths::GetResourcePath("assets/sounds/zen/select.mp3");
        const auto deselect_path = Foca::Core::Paths::GetResourcePath("assets/sounds/zen/deselect.mp3");

        bool ok;
        ok = Services::Audio().LoadSound(
            "select",
            select_path
            );

        if (!ok)
        {
            FOCA_LOG_ERROR("Failed to load sounds/select.mp3 ({}).", select_path.string());
        }

        ok = Services::Audio().LoadSound(
            "deselect",
            deselect_path);

        if (!ok)
        {
            FOCA_LOG_ERROR("Failed to load sounds/deselect.mp3 ({}).", deselect_path.string());
        }

        if (!CreateTrayIcon())
            FOCA_LOG_ERROR("Failed to create system tray icon.");

        ApplySettings();
        Show(); // Must be applied after applying settings.

        StartRpc();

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
            if (!::PostMessageW(hwnd_, WM_CLOSE, 0, 0))
            {
                FOCA_LOG_ERROR("Failed to post WM_CLOSE.");
                return "OK"; // TODO?
            }

            return "OK";
        }

        auto patch = Foca::Settings::SettingsSync::Parse(message);
        Foca::Settings::SettingsSync::Apply(settings_, patch);

        if (patch.overlay)
        {
            const auto& overlay = *patch.overlay;

            if (overlay.overlayOpacity)
                ApplyLayeredAttributes();

            if (overlay.backdropMaterial ||
                overlay.theme ||
                overlay.acrylicOpacity)
                Backdrop::Apply(hwnd_, settings_);

            if (overlay.darkModeColor ||
                overlay.lightModeColor)
            {
                Backdrop::Apply(hwnd_, settings_); // test this hasnt applied
                TriggerRedraw();
            }

            if (overlay.clickThrough)
                SetClickThrough(settings_.overlay.clickThrough);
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
                    ::PostMessageW(hwnd_, WM_HOTKEY_CHANGED, 0, 0);
                }
            }
        }

        return "OK";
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
        case WM_CREATE:
            ApplySettings();
            return 0;

        case WM_DESTROY:
            FOCA_LOG_INFO("WM_DESTROY");
            UnregisterHotkeys();

            ::PostQuitMessage(0);
            return 0;

        case WM_NCDESTROY: // Apparently guarantees you never retain a stale HWND.
            hwnd_ = nullptr;
            return 0;

        case WM_HOTKEY:
            FOCA_LOG_INFO("WM_HOTKEY");
            if (wParam == close_hotkey_id_)
                ::DestroyWindow(hwnd);
            else if (wParam == toggle_overlay_hotkey_id_)
                ::ShowWindow(hwnd_, !::IsWindowVisible(hwnd_));

            return 0;

        case WM_HOTKEY_CHANGED:
            RegisterHotkeys();
            return 0;

        case WM_SETTINGCHANGE: // React live if the user flips Windows between light/dark mode.
        {
            auto setting = reinterpret_cast<LPCWSTR>(lParam);

            if (setting
                && ::lstrcmpiW(setting, L"ImmersiveColorSet") == 0
                && settings_.overlay.theme == Foca::Theme::Mode::System)
            {
                Backdrop::Apply(hwnd, settings_);
            }

            return 0;
        }

        case WM_PAINT:
        {
            FOCA_LOG_INFO("WM_PAINT received. Backdrop material: {}", static_cast<int>(settings_.overlay.backdropMaterial));

            if (settings_.overlay.backdropMaterial == Foca::Backdrop::Material::Acrylic)
            {
                PAINTSTRUCT ps; // Acrylic is drawn by the accent policy; no GDI painting needed.
                ::BeginPaint(hwnd, &ps);
                ::EndPaint(hwnd, &ps);
                return 0;
            }

            bool darkMode =
                settings_.overlay.theme == Foca::Theme::Mode::Dark ||
                settings_.overlay.theme == Foca::Theme::Mode::System && Foca::Theme::SystemTheme::PrefersDarkMode();

            COLORREF tint = darkMode
                ? Foca::Settings::ParseHexColor(settings_.overlay.darkModeColor)
                : Foca::Settings::ParseHexColor(settings_.overlay.lightModeColor);

            PAINTSTRUCT ps;
            HDC hdc = ::BeginPaint(hwnd, &ps);

            HBRUSH brush = ::CreateSolidBrush(tint);
            ::FillRect(hdc, &ps.rcPaint, brush);
            ::DeleteObject(brush);

            ::EndPaint(hwnd, &ps);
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
                if (!::PostMessage(hwnd_, WM_CLOSE, 0, 0))
                    FOCA_LOG_ERROR("Failed to post WM_CLOSE.");

                break;
            }

            break;

        }

        return ::DefWindowProcW(hwnd, msg, wParam, lParam);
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
        nid_ = {};

        nid_.cbSize = sizeof(NOTIFYICONDATA);
        nid_.hWnd = hwnd_;
        nid_.uID = 1;
        nid_.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;

        nid_.uCallbackMessage = WM_TRAYICON;

        nid_.hIcon = ::LoadIconW(
            nullptr,
            IDI_APPLICATION
        );

        ::wcscpy_s(
            nid_.szTip,
            L"Foca"
        );

        return ::Shell_NotifyIconW(
            NIM_ADD,
            &nid_
        );
    }

    void OverlayWindow::RemoveTrayIcon()
    {
        ::Shell_NotifyIconW(
            NIM_DELETE,
            &nid_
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


        ::SetForegroundWindow(hwnd_); // Required so the menu closes correctly

        ::TrackPopupMenu(
            menu,
            TPM_RIGHTBUTTON,
            pt.x,
            pt.y,
            0,
            hwnd_,
            nullptr
        );

        ::DestroyMenu(menu);
    }

    void OverlayWindow::Show() const
    {
        if (!hwnd_)
            return;

        ::ShowWindow(hwnd_, SW_SHOW);
        TriggerRedraw();
    }

    void OverlayWindow::Hide() const
    {
        if (!hwnd_)
            return;

        ::ShowWindow(hwnd_, SW_HIDE);
    }

    void OverlayWindow::TriggerRedraw() const
    {
        ::UpdateWindow(hwnd_);
    }

    void OverlayWindow::ApplySettings() const
    {
        SetClickThrough(settings_.overlay.clickThrough); // clickThrough

        Backdrop::Apply(hwnd_, settings_); // backdropMaterial, acrylicOpacity, overlayTheme, darkModeColor, lightModeColor,

        ApplyLayeredAttributes(); // overlayOpacity

        ::PostMessageW(hwnd_, WM_HOTKEY_CHANGED, 0, 0);

        TriggerRedraw();
    }

    bool OverlayWindow::RegisterHotkey(int id, const Foca::Settings::Hotkey& hotkey, std::string_view name) const
    {
        const auto [mods, vk] = ParseHotkeyWin(hotkey);

        if (::RegisterHotKey(
            hwnd_,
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
            close_hotkey_id_,
            settings_.system.hotkeys.quit,
            "quit");

        RegisterHotkey(
            toggle_overlay_hotkey_id_,
            settings_.system.hotkeys.toggleOverlay,
            "toggle overlay");
    }

    void OverlayWindow::UnregisterHotkeys() const
    {
        if (!::UnregisterHotKey(hwnd_, close_hotkey_id_))
            FOCA_LOG_WARN("Failed to unregister quit hotkey.");

        if (!::UnregisterHotKey(hwnd_, toggle_overlay_hotkey_id_))
            FOCA_LOG_WARN("Failed to unregister toggle overlay hotkey.");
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

    void OverlayWindow::ApplyLayeredAttributes() const
    {
        if (!hwnd_)
            return;

        BYTE alpha = static_cast<BYTE>((settings_.overlay.overlayOpacity * 255 + 50) / 100); // Round to nearest integer

        if (!::SetLayeredWindowAttributes(hwnd_, 0, alpha, LWA_ALPHA))
        {
            FOCA_LOG_ERROR("Failed to SetLayeredWindowAttributes.");
        }
    }


    using Json = Foca::IPC::RpcServer::Json;


    bool OverlayWindow::StartRpc()
    {
        RegisterRpcMethods();
        return rpc_.Start();
    }


    void OverlayWindow::RegisterRpcMethods()
    {
        // Replaces "PING" -> "PONG". The GUI now expects lowercase "pong".
        rpc_.Register("ping", [](const Json&) { return "pong"; });

        // Replaces "CLOSE".
        rpc_.Register("overlay.close", [this](const Json&)
        {
            if (!::PostMessageW(hwnd_, WM_CLOSE, 0, 0))
            {
                FOCA_LOG_ERROR("Failed to post WM_CLOSE.");
                return false;
            }
            return true;   // the reply is sent before the window closes, since WM_CLOSE is only posted
        });

        // Replaces the settings-patch path. The patch arrives as params[0].
        rpc_.Register("settings.apply", [this](const Json& params)
        {
            try
            {
                return ApplySettingsPatch(params.at(0).dump());
            }
            catch (const std::exception& e)
            {
                FOCA_LOG_WARN("settings.apply failed: {}", e.what());
                return false;
            }
        });

        // Layers: stubs until the layering system is hooked in, so the GUI's Layers page works (empty) already.
        rpc_.Register("layers.get", [](const Json&)
        {
            return Json{ {"rev", 0}, {"focused_layer_id", 0}, {"layers", Json::array()} };
        });
        rpc_.Register("layers.move_window", [](const Json& p)
        {
            // HWND
            if (p.at(0).is_null())
            {
                return false;
            }

            const auto hwnd = reinterpret_cast<HWND>(static_cast<intptr_t>(p.at(0).get<int64_t>()));
            const auto layer_id = static_cast<Windowing::LayerId>(p.at(1).get<uint64_t>());   // use your real LayerId type

            Foca::Services::WindowManager().MoveWindowToExistingLayer(hwnd, layer_id);
            Foca::Services::WindowManager().ApplyFocusedLayerZOrder();
            Foca::Services::WindowManager().NotifyLayersChanged();
            return true;
        });
        rpc_.Register("layers.new_layer",   [](const Json& p)
        {
            // HWND
            if (p.at(0).is_null())
            {
                return false;
            }

            HWND hwnd = reinterpret_cast<HWND>(
                static_cast<intptr_t>(p.at(0).get<int64_t>())
            );

            Foca::Services::WindowManager().MoveWindowToNewLayer(hwnd);
            Foca::Services::WindowManager().ApplyFocusedLayerZOrder();
            Foca::Services::WindowManager().NotifyLayersChanged();
            return true;
        });
        rpc_.Register("layers.break_layer", [](const Json& p)
        {
            HWND hwnd = nullptr;

            if (!p.at(0).is_null())
            {
                hwnd = reinterpret_cast<HWND>(
                    static_cast<intptr_t>(p.at(0).get<int64_t>())
                );
            }

            const auto layer_id = static_cast<Windowing::LayerId>(p.at(1).get<uint64_t>());   // use your real LayerId type

            Foca::Services::WindowManager().BreakLayer(hwnd, layer_id);
            Foca::Services::WindowManager().NotifyLayersChanged();
            return true;
        });
    }


    void OverlayWindow::PublishLayers()
    {
        const auto& window_manager = Foca::Services::WindowManager();
        const auto snapshot = window_manager.GetLayersSnapshot();

        Json layers = Json::array();
        for (const Windowing::LayerView& layer_view : snapshot.layers_top_to_bottom)
        {
            Json windows = Json::array();
            for (HWND h : layer_view.windows_top_to_bottom)
            {
                windows.push_back(static_cast<int64_t>(reinterpret_cast<intptr_t>(h)));
            }

            Json layer = Json::object();
            layer["id"] = layer_view.id;
            layer["windows"] = std::move(windows);
            layers.push_back(std::move(layer));
        }

        const auto focused_layer_id = window_manager.GetFocusedLayerId();
        const uint64_t focused_window_hwnd =
            static_cast<int64_t>(reinterpret_cast<intptr_t>(window_manager.GetFocusedWindow()));

        Json snapshot_json = Json::object();
        snapshot_json["rev"] = ++snapshot_rev_;
        snapshot_json["focused_window_hwnd"] = focused_window_hwnd;
        snapshot_json["focused_layer_id"] =
            focused_layer_id
                ? nlohmann::json(*focused_layer_id)
                : nlohmann::json(nullptr);
        snapshot_json["layers"] = std::move(layers);

        {
            std::lock_guard lock(snapshot_mutex_);
            latest_snapshot_ = snapshot_json;
        }

        Json params = Json::array();
        params.push_back(snapshot_json);                       // exactly ONE element: the snapshot object
        FOCA_LOG_INFO("layers.changed params: {}", params.dump());
        rpc_.Notify("layers.changed", params);
    }

    // void OverlayWindow::PublishLayers()
    // {
    //     const Windowing::LayersSnapshot snapshot = Foca::Services::WindowManager().GetLayersSnapshot();   // atomic copy, takes the lock briefly

    //     FOCA_LOG_INFO(
    //         "PublishLayers: {} layers, gui connected = {}",
    //         snapshot.layers_top_to_bottom.size(),
    //         rpc_.IsConnected());

    //     Json layers = Json::array();
    //     for (const Windowing::LayerView& layer_view : snapshot.layers_top_to_bottom)
    //     {
    //         Json windows = Json::array();
    //         for (HWND h : layer_view.windows_top_to_bottom)
    //             windows.push_back(reinterpret_cast<intptr_t>(h));

    //         layers.push_back({ {"id", layer_view.id}, {"windows", windows} });
    //     }

    //     Json snapshot_json = {
    //         {"rev", ++snapshot_rev},
    //         {"focused_layer_id", /* focused layer id, or 0 */},
    //         {"layers", layers}
    //     };

    //     {
    //         std::lock_guard lock(snapshot_mutex_);
    //         latest_snapshot_ = snapshot_json; // served by layers.get
    //     }

    //     bool sent =
    //         rpc_.Notify("layers.changed", Json::array({ snapshot_json }));           // no-op if the GUI isn't connected

    //     FOCA_LOG_INFO(
    //         "PublishLayers: sent = {}, payload = {}",
    //         sent,
    //         snapshot_json.dump());
    // }


    bool OverlayWindow::ApplySettingsPatch(const std::string& message)
    {
        auto patch = Foca::Settings::SettingsSync::Parse(message);
        Foca::Settings::SettingsSync::Apply(settings_, patch);

        if (patch.overlay)
        {
            const auto& overlay = *patch.overlay;

            if (overlay.overlayOpacity)
                ApplyLayeredAttributes();

            if (overlay.backdropMaterial || overlay.theme || overlay.acrylicOpacity)
                Backdrop::Apply(hwnd_, settings_);

            if (overlay.darkModeColor || overlay.lightModeColor)
            {
                Backdrop::Apply(hwnd_, settings_);
                TriggerRedraw();
            }

            if (overlay.clickThrough)
                SetClickThrough(settings_.overlay.clickThrough);
        }

        if (patch.system)
        {
            const auto& system = *patch.system;

            if (system.hotkeys)
            {
                const auto& hotkeys = *system.hotkeys;
                if (hotkeys.quit || hotkeys.toggleClickThrough || hotkeys.toggleOverlay)
                    ::PostMessageW(hwnd_, WM_HOTKEY_CHANGED, 0, 0);
            }
        }

        return true;
    }
}
