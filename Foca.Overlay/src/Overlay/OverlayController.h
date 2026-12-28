#pragma once

#include <Windows.h>

#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "Settings/AppSettings.h"
#include "ControlWindow.h"
#include "OverlayWindow.h"


namespace Foca::Windowing
{
    class WindowManager;
}

namespace Foca::Overlay
{
    /// Owns an overlay window for each screen, the hotkeys and the settings. Applies the settings
    /// to the overlays and decides when they are visible.
    ///
    /// Use it only on the thread that called Start(), except for the methods marked otherwise.
    class OverlayController
    {
    public:
        /// The window manager must outlive this object. Start() starts it and Stop() stops it.
        explicit OverlayController(Windowing::WindowManager& window_manager);
        ~OverlayController();

        OverlayController(const OverlayController&) = delete;
        OverlayController& operator=(const OverlayController&) = delete;

        bool Start(HINSTANCE instance, Foca::Settings::AppSettings settings);

        /// Destroys the windows and stops the window events. Safe to call more than once.
        void Stop();

        const Foca::Settings::AppSettings& GetSettings() const { return settings_; }

        /// @return false if the user turned the dimming off with the hotkey.
        bool IsEnabled() const { return enabled_; }

        /// Closes the overlay soon, which ends the message loop. Can be called on any thread.
        /// @return false if it is closed already.
        bool RequestClose() const;

        /// Applies the patch soon, on the window's thread. Can be called on any thread.
        /// @return false if it is closed already.
        bool QueueSettingsPatch(Foca::Settings::json patch);

    private:
        enum HotkeyId
        {
            Quit = 1,
            ToggleOverlay = 2,
            ToggleLayer = 3,
        };

        void OnHotkey(int id);
        void OnUpdate();

        void ApplyHotkeys();
        void ApplyQueuedSettingsPatches();

        struct ScreenOverlay
        {
            std::string screen_id;
            std::unique_ptr<OverlayWindow> window;
        };

        /// @return false if the user chose not to dim the screen, or no window is open on it.
        bool ShouldDim(const ScreenOverlay& overlay) const;
        void UpdateVisibility() const;

        /// Adds, removes and moves overlays, so that each screen has one. They still need to be
        /// given to the window manager.
        /// @return the overlays that aren't needed anymore.
        std::vector<ScreenOverlay> MatchOverlaysToScreens();
        void OnScreensChanged();

        std::vector<HWND> GetOverlayHandles() const;

        Windowing::WindowManager& window_manager_;

        Foca::Settings::AppSettings settings_; // window thread only, so it needs no lock
        bool enabled_ = true; // toggled with the hotkey

        // Changes from other threads, waiting for the window thread.
        std::mutex queued_patches_mutex_;
        std::vector<Foca::Settings::json> queued_patches_;

        HINSTANCE instance_ = nullptr;

        ControlWindow control_;
        std::vector<ScreenOverlay> overlays_; // one for each screen
    };
}
