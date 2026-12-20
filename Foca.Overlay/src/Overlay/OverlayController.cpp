#include "pch.h"
#include "OverlayController.h"

#include <utility>

#include "Core/Log.h"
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
        instance_ = instance;
        settings_ = std::move(settings);

        const bool created = control_.Create(instance, {
            .on_hotkey = [this](int id) { OnHotkey(id); },
            .on_update = [this] { OnUpdate(); },
            // Only the windows: an overlay that was asked to close is still using its object.
            .on_close = [this] { for (auto& overlay : overlays_) overlay->Destroy(); },
            .on_screens_changed = [this] { OnScreensChanged(); } });

        if (!created)
            return false;

        overlays_.clear();
        MatchOverlaysToScreens();

        if (overlays_.empty())
            return false;

        // If a window is focused, this also moves the overlays up to just below the lit windows.
        window_manager_.Initialize(GetOverlayHandles());

        // Runs on the window event thread.
        window_manager_.SetOpenWindowsChangedCallback([this] { control_.RequestUpdate(); });

        ApplyHotkeys();
        UpdateVisibility(); // Last, so the overlays appear in the right place.

        return true;
    }

    void OverlayController::Stop()
    {
        // The windows go first. The window event thread can be inside a call that waits for
        // a window to answer a message, and waiting for that thread would then never end.
        control_.Destroy();
        overlays_.clear();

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
        for (const auto& overlay : overlays_)
            overlay->SetVisible(enabled_ && window_manager_.HasOpenWindowOnScreenOf(overlay->Handle()));
    }

    std::vector<std::unique_ptr<OverlayWindow>> OverlayController::MatchOverlaysToScreens()
    {
        const auto screens = window_manager_.GetScreenBounds();
        std::vector<std::unique_ptr<OverlayWindow>> removed;

        // Can happen for a moment while screens are switched or the PC wakes up.
        if (screens.empty())
        {
            FOCA_LOG_WARN("There are no screens. Keeping the overlays as they are.");
            return removed;
        }

        while (overlays_.size() > screens.size())
        {
            removed.push_back(std::move(overlays_.back()));
            overlays_.pop_back();
        }

        for (std::size_t i = 0; i < screens.size(); ++i)
        {
            const RECT& screen = screens[i];

            FOCA_LOG_INFO(
                "Screen {}: {}x{} at ({}, {})",
                i + 1,
                screen.right - screen.left,
                screen.bottom - screen.top,
                screen.left,
                screen.top);

            if (i < overlays_.size())
            {
                overlays_[i]->SetBounds(screen);
                continue;
            }

            auto overlay = std::make_unique<OverlayWindow>();

            // The screens before this one still work. Start() fails if there are none.
            if (!overlay->Create(instance_, screen, [this] { control_.Destroy(); }))
                break;

            overlay->SetClickThrough(settings_.overlay.click_through);
            overlay->SetAppearance(settings_.overlay);
            overlays_.push_back(std::move(overlay));
        }

        return removed;
    }

    void OverlayController::OnScreensChanged()
    {
        // Destroyed at the end, when the window manager doesn't use them anymore.
        const auto removed = MatchOverlaysToScreens();

        window_manager_.SetOverlays(GetOverlayHandles());
        UpdateVisibility();
    }

    std::vector<HWND> OverlayController::GetOverlayHandles() const
    {
        std::vector<HWND> handles;

        for (const auto& overlay : overlays_)
            handles.push_back(overlay->Handle());

        return handles;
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

        // Update the overlays once, however many patches there were (dragging a slider sends many).
        for (const auto& overlay : overlays_)
        {
            if (appearance_changed)
                overlay->SetAppearance(settings_.overlay);

            if (click_through_changed)
                overlay->SetClickThrough(settings_.overlay.click_through);
        }

        if (hotkeys_changed)
            ApplyHotkeys();
    }
}
