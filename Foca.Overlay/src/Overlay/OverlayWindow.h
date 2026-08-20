#pragma once

#include <windows.h>
#include <shellapi.h>

#include "Settings/Settings.h"
#include "Windowing/WindowMonitor.h"
#include "Windowing/WindowManager.h"

#pragma comment(lib, "Shell32.lib")


namespace Foca::Overlay
{
    class OverlayWindow
    {
    private:
        HWND          m_hWnd = nullptr;
        HINSTANCE     m_hInstance = nullptr;

        static constexpr UINT WM_TRAYICON = WM_APP + 1;
        NOTIFYICONDATA m_nid{};

        static constexpr const wchar_t* kClassName = L"Foca.Overlay.Class";
        static constexpr int kCloseHotkeyId = 1;
        static constexpr int kToggleOverlayHotkeyId = 2;

        std::filesystem::path m_settingsPath;
        Foca::Settings::Settings m_settings;
        Foca::Windowing::WindowManager m_wm;

    public:
        explicit OverlayWindow();
        ~OverlayWindow();

        OverlayWindow(const OverlayWindow&) = delete;
        OverlayWindow& operator=(const OverlayWindow&) = delete;

        bool Create(HINSTANCE hInstance);
        int RunMessageLoop();
        std::string HandlePipeMessage(const std::string& message);

    private:
        static LRESULT CALLBACK StaticWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
        LRESULT HandleMessage(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
        RECT ComputeOverlayRect() const;

        bool CreateTrayIcon();
        void RemoveTrayIcon();
        void ShowTrayMenu();

        void Show() const;
        void Hide() const;
        void TriggerRedraw() const;
        void ApplySettings() const;
        void RegisterHotkeys() const;
        void UnregisterHotkeys() const;
        void SetClickThrough(bool enabled) const;
        void ApplyLayeredAttributes() const;
    };
}