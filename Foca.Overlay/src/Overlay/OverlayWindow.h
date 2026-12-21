#pragma once

#include <Windows.h>

#include <functional>

#include "Settings/AppSettings.h"
#include "Fade.h"


namespace Foca::Overlay
{
    /// The window that dims everything below it on one screen. Only shows what it is told to:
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
        /// @param bounds The screen to cover.
        /// @param on_close Called when another program asks the window to close, which doesn't
        /// close it yet.
        bool Create(HINSTANCE instance, const RECT& bounds, std::function<void()> on_close);

        /// Does nothing if the window doesn't exist.
        void Destroy();

        HWND Handle() const { return hwnd_; }

        /// Covers another screen, or the same one after its size changed.
        void SetBounds(const RECT& bounds);

        /// @param animate Fade in or out, instead of changing at once.
        void SetVisible(bool visible, bool animate);
        void SetClickThrough(bool enabled) const;
        void SetAppearance(const Foca::Settings::OverlaySettings& settings);

    private:
        static LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);
        LRESULT HandleMessage(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);

        void Paint(HWND hwnd) const;

        void ApplyAppearance() const;
        void ApplyOpacity() const;
        void ContinueFade();

        static constexpr const wchar_t* class_name_ = L"Foca.Overlay.Class";
        static constexpr UINT_PTR fade_timer_ = 1;

        HWND hwnd_ = nullptr;
        RECT bounds_{};

        bool visible_ = false; // what was asked for. While fading out, the window still shows
        Fade fade_;

        std::function<void()> on_close_;
        Foca::Settings::OverlaySettings appearance_; // what the window shows now
    };
}
