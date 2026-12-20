#pragma once

#include <Windows.h>

#include <functional>

#include "Settings/AppSettings.h"


namespace Foca::Overlay
{
    /// The fullscreen window that dims everything below it. Only shows what it is told to:
    /// OverlayController decides when it is visible.
    ///
    /// Use it only on the thread that called Create().
    class OverlayWindow
    {
    public:
        OverlayWindow() = default;
        ~OverlayWindow();

        OverlayWindow(const OverlayWindow&) = delete;
        OverlayWindow& operator=(const OverlayWindow&) = delete;

        /// Creates the window hidden, below every other window.
        /// @param on_close Called when another program asks the window to close, which doesn't
        /// close it yet.
        bool Create(HINSTANCE instance, std::function<void()> on_close);

        /// Does nothing if the window doesn't exist.
        void Destroy();

        HWND Handle() const { return hwnd_; }

        void SetVisible(bool visible) const;
        void SetClickThrough(bool enabled) const;
        void SetAppearance(const Foca::Settings::OverlaySettings& settings);

    private:
        static LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
        LRESULT HandleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

        RECT ComputeOverlayRect() const;
        void Paint(HWND hwnd) const;

        static constexpr const wchar_t* class_name_ = L"Foca.Overlay.Class";

        HWND hwnd_ = nullptr;

        std::function<void()> on_close_;
        Foca::Settings::OverlaySettings appearance_; // what the window shows now
    };
}
