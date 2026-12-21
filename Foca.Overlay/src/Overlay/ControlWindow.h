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
    /// A window that is never shown. Receives the hotkeys and the requests from other threads,
    /// and ends the message loop when it closes. This is separate from OverlayWindow, so an
    /// overlay can be removed without quitting.
    ///
    /// Use it only on the thread that called Create(), except for the methods marked otherwise.
    class ControlWindow
    {
    public:
        /// All of these run on the window's thread.
        struct Callbacks
        {
            std::function<void(int id)> on_hotkey;
            std::function<void()> on_update; // see RequestUpdate()
            std::function<void()> on_close;  // the window is closing, however that started
            std::function<void()> on_screens_changed; // one was added, removed, moved or resized
        };

        ControlWindow() = default;
        ~ControlWindow();

        ControlWindow(const ControlWindow&) = delete;
        ControlWindow& operator=(const ControlWindow&) = delete;

        bool Create(HINSTANCE instance, Callbacks callbacks);

        /// Also ends the thread's message loop. Does nothing if the window doesn't exist.
        void Destroy();

        /// Replaces the hotkey with this id. std::nullopt removes it.
        void SetHotkey(int id, const std::optional<Foca::Settings::Hotkey>& hotkey, std::string_view name);

        /// Closes the window soon, on its own thread. Can be called on any thread.
        /// @return false if there is no window.
        bool RequestClose() const;

        /// Calls on_update soon, on the window's thread. Can be called on any thread.
        /// @return false if there is no window.
        bool RequestUpdate() const;

    private:
        static LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);
        LRESULT HandleMessage(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);

        bool Post(UINT msg) const;

        static constexpr UINT WM_UPDATE_REQUESTED = WM_APP + 10;
        static constexpr const wchar_t* class_name_ = L"Foca.Overlay.Control.Class";

        std::atomic<HWND> hwnd_ = nullptr; // set by the window's thread, read by any thread

        Callbacks callbacks_;
        std::set<int> registered_hotkeys_;
    };
}
