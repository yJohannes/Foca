#pragma once

#include <Windows.h>

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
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

        /// @return false if the user turned the dimming off. Can be called on any thread.
        bool IsEnabled() const { return enabled_; }

        /// @return false if the user turned the dimming off, or chose not to dim the screen that
        /// `hwnd` is on.
        bool IsEnabledOnScreenOf(HWND hwnd) const;

        /// The language setting. Can be called on any thread.
        std::string GetLanguage() const;

        /// Turns the dimming on or off soon, on the window's thread. The layers are kept.
        /// Can be called on any thread.
        /// @return false if it is closed already.
        bool RequestEnabled(bool enabled);

        /// Called on the window's thread after the dimming was turned on or off, however that started.
        void SetEnabledChangedCallback(std::function<void(bool)> callback) { on_enabled_changed_ = std::move(callback); }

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
        void SetEnabled(bool enabled);

        void ApplyHotkeys();
        void ApplyLanguage();
        void ApplyQueuedSettingsPatches();

        struct ScreenOverlay
        {
            std::string screen_id;
            std::unique_ptr<OverlayWindow> window;
        };

        /// @return false if the user chose not to dim the screen.
        bool IsChosen(const ScreenOverlay& overlay) const;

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
        std::atomic<bool> enabled_ = true; // changed only on the window thread
        std::function<void(bool)> on_enabled_changed_;

        // A copy of the setting for other threads.
        mutable std::mutex language_mutex_;
        std::string language_;

        // Changes from other threads, waiting for the window thread.
        std::mutex queue_mutex_;
        std::vector<Foca::Settings::json> queued_patches_;
        std::optional<bool> queued_enabled_;

        HINSTANCE instance_ = nullptr;

        ControlWindow control_;
        std::vector<ScreenOverlay> overlays_; // one for each screen
    };
}
