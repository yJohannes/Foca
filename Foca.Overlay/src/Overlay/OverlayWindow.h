#pragma once

#include <Windows.h>

#include <atomic>
#include <functional>
#include <optional>
#include <set>
#include <string_view>

#include "Settings/AppSettings.h"


namespace Foca::Overlay
{
    /// The fullscreen window that dims everything below it. Only shows what it is told to:
    /// OverlayController decides when it is visible and what the hotkeys do.
    ///
    /// Use it only on the thread that called Create(), except for the methods marked otherwise.
    class OverlayWindow
    {
    public:
        /// Both run on the window's thread.
        struct Callbacks
        {
            std::function<void(int id)> on_hotkey;
            std::function<void()> on_update; // see RequestUpdate()
        };

        OverlayWindow() = default;
        ~OverlayWindow();

        OverlayWindow(const OverlayWindow&) = delete;
        OverlayWindow& operator=(const OverlayWindow&) = delete;

        /// Creates the window hidden, below every other window.
        bool Create(HINSTANCE instance, Callbacks callbacks);

        /// Also ends the thread's message loop. Does nothing if the window doesn't exist.
        void Destroy();

        HWND Handle() const { return hwnd_; }

        void SetVisible(bool visible) const;
        void SetClickThrough(bool enabled) const;
        void SetAppearance(const Foca::Settings::OverlaySettings& settings);

        /// Replaces the hotkey with this id. std::nullopt removes it.
        void SetHotkey(int id, const std::optional<Foca::Settings::Hotkey>& hotkey, std::string_view name);

        /// Closes the window soon, on its own thread. Can be called on any thread.
        /// @return false if there is no window.
        bool RequestClose() const;

        /// Calls on_update soon, on the window's thread. Can be called on any thread.
        /// @return false if there is no window.
        bool RequestUpdate() const;

    private:
        static LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
        LRESULT HandleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

        RECT ComputeOverlayRect() const;
        void Paint(HWND hwnd) const;
        bool Post(UINT msg) const;

        static constexpr UINT WM_UPDATE_REQUESTED = WM_APP + 10;
        static constexpr const wchar_t* class_name_ = L"Foca.Overlay.Class";

        std::atomic<HWND> hwnd_ = nullptr; // set by the window's thread, read by any thread

        Callbacks callbacks_;
        Foca::Settings::OverlaySettings appearance_; // what the window shows now
        std::set<int> registered_hotkeys_;
    };
}
