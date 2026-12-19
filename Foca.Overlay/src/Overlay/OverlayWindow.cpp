#include "pch.h"
#include "OverlayWindow.h"

#include <format>

#include "App/Services.h"
#include "Core/Log.h"
#include "Core/Paths.h"
#include "Core/Color.h"
#include "Theme/SystemTheme.h"
#include "Settings/SettingsManager.h"
#include "Settings/SettingsSync.h"
#include "Windowing/Model/Types.h"
#include "Windowing/Policy/ZOrderPlanner.h"
#include "Backdrop.h"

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
        // The pipe and window event threads use the services, so both have to stop before
        // the services go away. They can also be inside a call that waits for this window
        // to answer a message, which would deadlock the joins. After a tray quit the window
        // still exists; destroying it releases any call that is waiting.
        if (hwnd_)
            ::DestroyWindow(hwnd_);

        rpc_.Stop();
        Services::Shutdown();
    }

    bool OverlayWindow::Create(HINSTANCE instance)
    {

        hinstance_ = instance;

        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = &OverlayWindow::WindowProc;
        wc.hInstance = instance;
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
        if (settings_.overlay.click_through)
            exStyle |= WS_EX_TRANSPARENT;

        RECT rect = ComputeOverlayRect();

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

            if (overlay.backdrop_material
                || overlay.theme
                || overlay.acrylic_opacity
                || overlay.overlay_opacity)
                Backdrop::Apply(hwnd_, settings_.overlay);

            if (overlay.dark_mode_color ||
                overlay.light_mode_color)
            {
                Backdrop::Apply(hwnd_, settings_.overlay); // test this hasnt applied
                TriggerRedraw();
            }

            if (overlay.click_through)
                SetClickThrough(settings_.overlay.click_through);
        }

        if (patch.system)
        {
            const auto& system = *patch.system;

            if (system.hotkeys)
            {
                const auto& hotkeys = *system.hotkeys;

                if (hotkeys.quit ||
                    hotkeys.toggle_overlay)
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

        case WM_SETTINGS_PATCH_QUEUED:
            ApplyQueuedSettingsPatches();
            return 0;

        case WM_SETTINGCHANGE: // React live if the user flips Windows between light/dark mode.
        {
            auto setting = reinterpret_cast<LPCWSTR>(lParam);

            if (setting
                && ::lstrcmpiW(setting, L"ImmersiveColorSet") == 0
                && settings_.overlay.theme == Foca::Theme::Mode::System)
            {
                Backdrop::Apply(hwnd, settings_.overlay);
            }

            return 0;
        }

        case WM_PAINT:
        {
            FOCA_LOG_INFO("WM_PAINT received. Backdrop material: {}", static_cast<int>(settings_.overlay.backdrop_material));

            if (settings_.overlay.backdrop_material == Foca::Backdrop::Material::Acrylic)
            {
                PAINTSTRUCT ps; // Acrylic is drawn by the accent policy; no GDI painting needed.
                ::BeginPaint(hwnd, &ps);
                ::EndPaint(hwnd, &ps);
                return 0;
            }

            bool darkMode =
                settings_.overlay.theme == Foca::Theme::Mode::Dark ||
                settings_.overlay.theme == Foca::Theme::Mode::System && Foca::Theme::SystemTheme::PrefersDarkMode();

            const COLORREF tint = Foca::Core::ParseHexColor(darkMode
                ? settings_.overlay.dark_mode_color
                : settings_.overlay.light_mode_color).value_or(RGB(0, 0, 0));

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
        SetClickThrough(settings_.overlay.click_through); // clickThrough

        Backdrop::Apply(hwnd_, settings_.overlay);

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

        const auto& quit_hotkey = settings_.system.hotkeys.quit;
        const auto& toggle_hotkey = settings_.system.hotkeys.toggle_overlay;

        if (quit_hotkey)
        {
            RegisterHotkey(
                close_hotkey_id_,
                *quit_hotkey,
                "quit");
        }

        if (toggle_hotkey)
        {
            RegisterHotkey(
                toggle_overlay_hotkey_id_,
                *toggle_hotkey,
                "toggle overlay");
        }
    }

    void OverlayWindow::UnregisterHotkeys() const
    {
        const auto unregister = [this](int id, const char* name)
        {
            if (::UnregisterHotKey(hwnd_, id))
                return;

            // Expected when the hotkey was cleared or never registered.
            if (const auto error = ::GetLastError(); error != ERROR_HOTKEY_NOT_REGISTERED)
                FOCA_LOG_WARN("Failed to unregister {} hotkey. Error: {}", name, error);
        };

        unregister(close_hotkey_id_, "quit");
        unregister(toggle_overlay_hotkey_id_, "toggle overlay");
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


    using Json = Foca::Ipc::RpcServer::Json;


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
            const HWND hwnd = hwnd_;

            if (!hwnd || !::PostMessageW(hwnd, WM_CLOSE, 0, 0))
            {
                FOCA_LOG_ERROR("Failed to post WM_CLOSE.");
                return false;
            }
            return true;   // the reply is sent before the window closes, since WM_CLOSE is only posted
        });

        // The patch arrives as params[0]. True means it was accepted: the window thread applies it
        // right after, so this thread never waits for the window.
        rpc_.Register("settings.apply", [this](const Json& params)
        {
            try
            {
                return QueueSettingsPatch(Foca::Settings::SettingsSync::Parse(params.at(0).dump()));
            }
            catch (const std::exception& e)
            {
                FOCA_LOG_WARN("settings.apply failed: {}", e.what());
                return false;
            }
        });

        // Built on demand: windows that were open before the overlay started don't trigger a layers.changed.
        rpc_.Register("layers.get", [this](const Json&)
        {
            return BuildLayersSnapshot();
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
            return true;
        });
        rpc_.Register("layers.new_layer",   [](const Json& p) -> Json
        {
            // HWND
            if (p.at(0).is_null())
            {
                return false;
            }

            HWND hwnd = reinterpret_cast<HWND>(
                static_cast<intptr_t>(p.at(0).get<int64_t>())
            );

            const auto id = Foca::Services::WindowManager().MoveWindowToNewLayer(hwnd);
            Foca::Services::WindowManager().ApplyFocusedLayerZOrder();
            return id ? Json(*id) : Json(nullptr);       // the id of the layer the window is in now

            // Foca::Services::WindowManager().MoveWindowToNewLayer(hwnd);
            // return true;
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
            return true;
        });
    }


    OverlayWindow::Json OverlayWindow::BuildLayersSnapshot()
    {
        // Held while reading the layers, so a higher rev always means newer contents.
        std::lock_guard lock(snapshot_mutex_);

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

        return snapshot_json;
    }


    void OverlayWindow::PublishLayers()
    {
        Json params = Json::array();
        params.push_back(BuildLayersSnapshot());                       // exactly ONE element: the snapshot object
        FOCA_LOG_INFO("layers.changed params: {}", params.dump());
        rpc_.Notify("layers.changed", params);
    }


    bool OverlayWindow::QueueSettingsPatch(Foca::Settings::SettingsPatch patch)
    {
        // Posting to a null window would post to this thread instead.
        const HWND hwnd = hwnd_;

        if (!hwnd)
            return false;

        std::lock_guard lock(queued_patches_mutex_);
        queued_patches_.push_back(std::move(patch));

        // One message is enough for everything in the queue. Posting more could keep the
        // window thread too busy to get to its other messages, such as quitting.
        if (queued_patches_.size() > 1 || ::PostMessageW(hwnd, WM_SETTINGS_PATCH_QUEUED, 0, 0))
            return true;

        queued_patches_.pop_back();
        return false;
    }


    void OverlayWindow::ApplyQueuedSettingsPatches()
    {
        std::vector<Foca::Settings::SettingsPatch> patches;

        {
            std::lock_guard lock(queued_patches_mutex_);
            patches.swap(queued_patches_);
        }

        bool backdrop_changed = false;
        bool click_through_changed = false;
        bool hotkeys_changed = false;

        for (const auto& patch : patches)
        {
            Foca::Settings::SettingsSync::Apply(settings_, patch);

            if (patch.overlay)
            {
                const auto& overlay = *patch.overlay;

                backdrop_changed |= overlay.backdrop_material
                    || overlay.theme
                    || overlay.acrylic_opacity
                    || overlay.overlay_opacity
                    || overlay.dark_mode_color
                    || overlay.light_mode_color;

                click_through_changed |= overlay.click_through.has_value();
            }

            if (patch.system && patch.system->hotkeys)
                hotkeys_changed |= patch.system->hotkeys->quit || patch.system->hotkeys->toggle_overlay;
        }

        // Update the window once, however many patches there were (dragging a slider sends many).
        if (backdrop_changed)
        {
            Backdrop::Apply(hwnd_, settings_.overlay);
            TriggerRedraw();
        }

        if (click_through_changed)
            SetClickThrough(settings_.overlay.click_through);

        if (hotkeys_changed)
            RegisterHotkeys();
    }
}
