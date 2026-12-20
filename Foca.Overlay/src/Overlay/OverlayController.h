#pragma once

#include <Windows.h>

#include <mutex>
#include <vector>

#include "Settings/AppSettings.h"
#include "Settings/SettingsPatch.h"
#include "ControlWindow.h"
#include "OverlayWindow.h"


namespace Foca::Windowing
{
    class WindowManager;
}

namespace Foca::Overlay
{
    /// Owns the overlay window, the hotkeys and the settings. Applies the settings to the window
    /// and decides when it is visible.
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

        /// Closes the overlay soon, which ends the message loop. Can be called on any thread.
        /// @return false if it is closed already.
        bool RequestClose() const;

        /// Applies the patch soon, on the window's thread. Can be called on any thread.
        /// @return false if it is closed already.
        bool QueueSettingsPatch(Foca::Settings::SettingsPatch patch);

    private:
        enum HotkeyId
        {
            Quit = 1,
            ToggleOverlay = 2,
        };

        void OnHotkey(int id);
        void OnUpdate();

        void ApplyHotkeys();
        void ApplyQueuedSettingsPatches();
        void UpdateVisibility() const;

        Windowing::WindowManager& window_manager_;

        Foca::Settings::AppSettings settings_; // window thread only, so it needs no lock
        bool enabled_ = true; // toggled with the hotkey

        // Changes from other threads, waiting for the window thread.
        std::mutex queued_patches_mutex_;
        std::vector<Foca::Settings::SettingsPatch> queued_patches_;

        ControlWindow control_;
        OverlayWindow window_;
    };
}
