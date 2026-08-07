#pragma once

#include <windows.h>

#include "Settings/Settings.h"


namespace Foca::Overlay
{
    class OverlayWindow
    {
    private:
        HWND          m_hWnd = nullptr;
        HINSTANCE     m_hInstance = nullptr;

        static constexpr const wchar_t* kClassName = L"Foca.Overlay.Class";
        static constexpr int kCloseHotkeyId = 1;
        static constexpr int kToggleOverlayHotkeyId = 2;

        Foca::Settings::Settings m_settings;
        std::filesystem::path m_settingsPath;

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