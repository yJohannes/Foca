#pragma once

#include <Windows.h>

#include <cstddef>
#include <mutex>
#include <string>

#include "Input/InputManager.h"
#include "Settings/Settings.h"
#include "IPC/RpcServer.h"


namespace Foca::Overlay
{
    class OverlayWindow
    {
    public:
        explicit OverlayWindow();
        ~OverlayWindow();

        OverlayWindow(const OverlayWindow&) = delete;
        OverlayWindow& operator=(const OverlayWindow&) = delete;

        bool Create(HINSTANCE hInstance);
        int RunMessageLoop();

        bool StartRpc();                       // call once the window exists (replaces pipeServer.Start())

        std::string HandlePipeMessage(const std::string& message);

    private:
        static LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
        LRESULT HandleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
        RECT ComputeOverlayRect() const;

        bool CreateTrayIcon();
        void RemoveTrayIcon();
        void ShowTrayMenu();

        void Show() const;
        void Hide() const;
        void TriggerRedraw() const;
        void ApplySettings() const;
        bool RegisterHotkey(int id, const Foca::Settings::Hotkey& hotkey, std::string_view name) const; // MUST BE CALLED INSIDE MESSAGE LOOP !!
        void RegisterHotkeys() const; // MUST BE CALLED INSIDE MESSAGE LOOP !!
        void UnregisterHotkeys() const; // MUST BE CALLED INSIDE MESSAGE LOOP !!
        void SetClickThrough(bool enabled) const;
        void ApplyLayeredAttributes() const;

        void RegisterRpcMethods();
        void PublishLayers();
        bool ApplySettingsPatch(const std::string& json);   // the old settings half of HandlePipeMessage

    private:
        HWND          hwnd_ = nullptr;
        HINSTANCE     hinstance_ = nullptr;

        static constexpr UINT WM_TRAYICON = WM_APP + 1;
        static constexpr UINT WM_HOTKEY_CHANGED = WM_APP + 10;
        NOTIFYICONDATA nid_{};

        static constexpr const wchar_t* class_name_ = L"Foca.Overlay.Class";
        static constexpr int close_hotkey_id_ = 1;
        static constexpr int toggle_overlay_hotkey_id_ = 2;

        std::filesystem::path settings_path_;
        Foca::Settings::Settings settings_;

        Foca::Input::InputManager input_manager_;

        using Json = Foca::IPC::RpcServer::Json;

        std::mutex snapshot_mutex_;
        Json latest_snapshot_ = { {"rev", 0}, {"focusedLayerId", 0}, {"layers", Json::array()} };
        size_t snapshot_rev_ = 0;

        // Keep this the LAST member: members are destroyed in reverse order, so the pipe thread
        // stops before the rest of the window goes away.
        Foca::IPC::RpcServer rpc_{ L"Foca" };
    };
}
