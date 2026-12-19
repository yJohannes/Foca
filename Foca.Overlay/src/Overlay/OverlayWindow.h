#pragma once

#include <Windows.h>

#include <atomic>
#include <cstddef>
#include <mutex>
#include <string_view>
#include <vector>

#include "Settings/AppSettings.h"
#include "Settings/SettingsPatch.h"
#include "Ipc/RpcServer.h"


namespace Foca::Windowing
{
    class WindowManager;
}

namespace Foca::Overlay
{
    class OverlayWindow
    {
    public:
        /// The window manager must outlive this object. Create() starts it and the destructor
        /// stops it, because its callbacks use this window.
        explicit OverlayWindow(Windowing::WindowManager& window_manager);
        ~OverlayWindow();

        OverlayWindow(const OverlayWindow&) = delete;
        OverlayWindow& operator=(const OverlayWindow&) = delete;

        bool Create(HINSTANCE instance);
        int RunMessageLoop();

    private:
        static LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
        LRESULT HandleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
        RECT ComputeOverlayRect() const;

        void Show() const;
        void UpdateVisibility() const; // window thread only
        void TriggerRedraw() const;
        void ApplySettings() const;
        bool RegisterHotkey(int id, const Foca::Settings::Hotkey& hotkey, std::string_view name) const; // MUST BE CALLED INSIDE MESSAGE LOOP !!
        void RegisterHotkeys() const; // MUST BE CALLED INSIDE MESSAGE LOOP !!
        void UnregisterHotkeys() const; // MUST BE CALLED INSIDE MESSAGE LOOP !!
        void SetClickThrough(bool enabled) const;

        bool StartRpc(); // call once the window exists
        void RegisterRpcMethods();
        void PublishLayers();
        Foca::Ipc::RpcServer::Json BuildLayersSnapshot();

        bool QueueSettingsPatch(Foca::Settings::SettingsPatch patch); // any thread
        void ApplyQueuedSettingsPatches();                            // window thread only

    private:
        Windowing::WindowManager& window_manager_;

        std::atomic<HWND> hwnd_ = nullptr; // set by the window thread, also read by the pipe thread

        static constexpr UINT WM_HOTKEY_CHANGED = WM_APP + 10;
        static constexpr UINT WM_SETTINGS_PATCH_QUEUED = WM_APP + 11;
        static constexpr UINT WM_OPEN_WINDOWS_CHANGED = WM_APP + 12;

        static constexpr const wchar_t* class_name_ = L"Foca.Overlay.Class";
        static constexpr int close_hotkey_id_ = 1;
        static constexpr int toggle_overlay_hotkey_id_ = 2;

        Foca::Settings::AppSettings settings_; // window thread only, so it needs no lock

        bool enabled_ = true; // toggled with the hotkey; window thread only

        // Changes from the pipe thread, waiting for the window thread.
        std::mutex queued_patches_mutex_;
        std::vector<Foca::Settings::SettingsPatch> queued_patches_;

        using Json = Foca::Ipc::RpcServer::Json;

        std::mutex snapshot_mutex_; // guards snapshot_rev_, see BuildLayersSnapshot
        size_t snapshot_rev_ = 0;

        // Keep this the LAST member: members are destroyed in reverse order, so the pipe thread
        // stops before the rest of the window goes away.
        Foca::Ipc::RpcServer rpc_{ L"Foca" };
    };
}
