#include "pch.h"
#include "OverlayController.h"

#include <utility>

#include "Settings/SettingsSync.h"
#include "Windowing/Tracking/WindowManager.h"


namespace Foca::Overlay
{
    OverlayController::OverlayController(Windowing::WindowManager& window_manager)
        : window_manager_(window_manager)
    {
    }

    OverlayController::~OverlayController()
    {
        Stop();
    }

    bool OverlayController::Start(HINSTANCE instance, Foca::Settings::AppSettings settings)
    {
        settings_ = std::move(settings);

        const bool created = control_.Create(instance, {
            .on_hotkey = [this](int id) { OnHotkey(id); },
            .on_update = [this] { OnUpdate(); },
            .on_close = [this] { window_.Destroy(); } });

        if (!created || !window_.Create(instance, [this] { control_.Destroy(); }))
            return false;

        // If a window is focused, this also moves the overlay up to just below its layer.
        window_manager_.Initialize({ window_.Handle() });

        // Runs on the window event thread.
        window_manager_.SetOpenWindowsChangedCallback([this] { control_.RequestUpdate(); });

        window_.SetClickThrough(settings_.overlay.click_through);
        window_.SetAppearance(settings_.overlay);
        ApplyHotkeys();
        UpdateVisibility(); // Last, so the window appears with the settings applied.

        return true;
    }

    void OverlayController::Stop()
    {
        // The windows go first. The window event thread can be inside a call that waits for
        // a window to answer a message, and waiting for that thread would then never end.
        control_.Destroy();
        window_.Destroy();

        window_manager_.Shutdown();
        window_manager_.SetOpenWindowsChangedCallback(nullptr);
    }

    bool OverlayController::RequestClose() const
    {
        return control_.RequestClose();
    }

    bool OverlayController::QueueSettingsPatch(Foca::Settings::SettingsPatch patch)
    {
        std::lock_guard lock(queued_patches_mutex_);
        queued_patches_.push_back(std::move(patch));

        // One request is enough for everything in the queue. More could keep the window
        // thread too busy to get to its other messages, such as quitting.
        if (queued_patches_.size() > 1 || control_.RequestUpdate())
            return true;

        queued_patches_.pop_back();
        return false;
    }

    void OverlayController::OnHotkey(int id)
    {
        switch (id)
        {
        case Quit:
            control_.Destroy();
            break;

        case ToggleOverlay:
            // Ignored while no window is open: the overlay is hidden then, so toggling
            // it would change nothing on the screen.
            if (window_manager_.HasOpenWindow())
            {
                enabled_ = !enabled_;
                UpdateVisibility();
            }
            break;
        }
    }

    void OverlayController::OnUpdate()
    {
        ApplyQueuedSettingsPatches();
        UpdateVisibility();
    }

    void OverlayController::UpdateVisibility() const
    {
        // With every window on the screen minimized there is nothing to put the overlay behind,
        // so show the desktop as it is.
        window_.SetVisible(enabled_ && window_manager_.HasOpenWindowOnScreenOf(window_.Handle()));
    }

    void OverlayController::ApplyHotkeys()
    {
        control_.SetHotkey(Quit, settings_.system.hotkeys.quit, "quit");
        control_.SetHotkey(ToggleOverlay, settings_.system.hotkeys.toggle_overlay, "toggle overlay");
    }

    void OverlayController::ApplyQueuedSettingsPatches()
    {
        std::vector<Foca::Settings::SettingsPatch> patches;

        {
            std::lock_guard lock(queued_patches_mutex_);
            patches.swap(queued_patches_);
        }

        bool appearance_changed = false;
        bool click_through_changed = false;
        bool hotkeys_changed = false;

        for (const auto& patch : patches)
        {
            Foca::Settings::SettingsSync::Apply(settings_, patch);

            if (patch.overlay)
            {
                const auto& overlay = *patch.overlay;

                appearance_changed |= overlay.backdrop_material
                    || overlay.theme
                    || overlay.acrylic_opacity
                    || overlay.overlay_opacity
                    || overlay.dark_mode_color
                    || overlay.light_mode_color;

                click_through_changed |= overlay.click_through.has_value();
            }

            if (patch.system && patch.system->hotkeys)
                hotkeys_changed |= patch.system->hotkeys->quit || patch.system->hotkeys->toggle_overlay;
        }

        // Update the window once, however many patches there were (dragging a slider sends many).
        if (appearance_changed)
            window_.SetAppearance(settings_.overlay);

        if (click_through_changed)
            window_.SetClickThrough(settings_.overlay.click_through);

        if (hotkeys_changed)
            ApplyHotkeys();
    }
}
