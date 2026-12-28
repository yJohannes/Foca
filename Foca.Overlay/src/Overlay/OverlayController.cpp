#include "pch.h"
#include "OverlayController.h"

#include <algorithm>
#include <tuple>
#include <utility>

#include "Core/Log.h"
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
            .on_close = [this] { for (auto& overlay : overlays_) overlay.window->Destroy(); },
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
        ApplyLanguage();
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

    bool OverlayController::QueueSettingsPatch(Foca::Settings::json patch)
    {
        std::lock_guard lock(queue_mutex_);
        queued_patches_.push_back(std::move(patch));

        // One request is enough for everything in the queue. More could keep the window
        // thread too busy to get to its other messages, such as quitting.
        if (queued_patches_.size() > 1 || control_.RequestUpdate())
            return true;

        queued_patches_.pop_back();
        return false;
    }

    bool OverlayController::RequestEnabled(bool enabled)
    {
        std::lock_guard lock(queue_mutex_);
        queued_enabled_ = enabled;

        if (control_.RequestUpdate())
            return true;

        queued_enabled_.reset();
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
            // Ignored while there is nothing to dim: the overlays are hidden then, so
            // toggling them would change nothing on the screens.
            if (std::ranges::any_of(overlays_, [this](const auto& overlay) { return ShouldDim(overlay); }))
            {
                SetEnabled(!enabled_);
            }
            break;

        case ToggleLayer:
            window_manager_.ToggleLayerOfFocusedWindow();
            break;
        }
    }

    void OverlayController::OnUpdate()
    {
        ApplyQueuedSettingsPatches();

        std::optional<bool> enabled;

        {
            std::lock_guard lock(queue_mutex_);
            enabled = std::exchange(queued_enabled_, std::nullopt);
        }

        if (enabled)
            SetEnabled(*enabled);

        UpdateVisibility();
    }

    void OverlayController::SetEnabled(bool enabled)
    {
        if (enabled_ == enabled)
            return;

        enabled_ = enabled;
        UpdateVisibility();

        if (on_enabled_changed_)
            on_enabled_changed_(enabled);
    }

    bool OverlayController::IsChosen(const ScreenOverlay& overlay) const
    {
        const auto& undimmed = settings_.overlay.undimmed_screens;

        return std::ranges::find(undimmed, overlay.screen_id) == undimmed.end();
    }

    bool OverlayController::IsEnabledOnScreenOf(HWND hwnd) const
    {
        return enabled_ && std::ranges::any_of(overlays_, [&](const ScreenOverlay& overlay)
        {
            return IsChosen(overlay) && window_manager_.AreOnSameScreen(overlay.window->Handle(), hwnd);
        });
    }

    bool OverlayController::ShouldDim(const ScreenOverlay& overlay) const
    {
        if (!IsChosen(overlay))
            return false;

        const HWND handle = overlay.window->Handle();

        // With every window on the screen minimized there is nothing to put the overlay behind,
        // so show the desktop as it is.
        return window_manager_.IsOverlayPlaced(handle) && window_manager_.HasOpenWindowOnScreenOf(handle);
    }

    void OverlayController::UpdateVisibility() const
    {
        for (const auto& overlay : overlays_)
            overlay.window->SetVisible(enabled_ && ShouldDim(overlay), settings_.overlay.fade);
    }

    std::vector<OverlayController::ScreenOverlay> OverlayController::MatchOverlaysToScreens()
    {
        const auto screens = window_manager_.GetScreens();
        std::vector<ScreenOverlay> removed;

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
            const auto& [id, bounds] = screens[i];

            FOCA_LOG_INFO(
                "Screen {}: {}x{} at ({}, {})",
                i + 1,
                bounds.right - bounds.left,
                bounds.bottom - bounds.top,
                bounds.left,
                bounds.top);

            if (i < overlays_.size())
            {
                overlays_[i].screen_id = id;
                overlays_[i].window->SetBounds(bounds);
                continue;
            }

            auto window = std::make_unique<OverlayWindow>();

            // The screens before this one still work. Start() fails if there are none.
            if (!window->Create(instance_, bounds, [this] { control_.Destroy(); }))
                break;

            window->SetClickThrough(settings_.overlay.click_through);
            window->SetAppearance(settings_.overlay);
            overlays_.push_back({ id, std::move(window) });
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
            handles.push_back(overlay.window->Handle());

        return handles;
    }

    void OverlayController::ApplyHotkeys()
    {
        control_.SetHotkey(Quit, settings_.system.hotkeys.quit, "quit");
        control_.SetHotkey(ToggleOverlay, settings_.system.hotkeys.toggle_overlay, "toggle overlay");
        control_.SetHotkey(ToggleLayer, settings_.system.hotkeys.toggle_layer, "toggle layer");
    }

    void OverlayController::ApplyLanguage()
    {
        std::lock_guard lock(language_mutex_);
        language_ = settings_.system.language;
    }

    std::string OverlayController::GetLanguage() const
    {
        std::lock_guard lock(language_mutex_);
        return language_;
    }

    void OverlayController::ApplyQueuedSettingsPatches()
    {
        std::vector<Foca::Settings::json> patches;

        {
            std::lock_guard lock(queue_mutex_);
            patches.swap(queued_patches_);
        }

        const auto before = settings_;

        for (const auto& patch : patches)
            Foca::Settings::ApplyPatch(settings_, patch);

        // Each overlay window takes these together.
        const auto appearance = [](const Foca::Settings::OverlaySettings& o)
        {
            return std::tie(o.backdrop_material, o.theme, o.acrylic_opacity, o.overlay_opacity, o.dark_mode_color, o.light_mode_color);
        };

        const bool appearance_changed = appearance(settings_.overlay) != appearance(before.overlay);
        const bool click_through_changed = settings_.overlay.click_through != before.overlay.click_through;
        const bool hotkeys_changed = settings_.system.hotkeys != before.system.hotkeys;

        // Update the overlays once, however many patches there were (dragging a slider sends many).
        for (const auto& overlay : overlays_)
        {
            if (appearance_changed)
                overlay.window->SetAppearance(settings_.overlay);

            if (click_through_changed)
                overlay.window->SetClickThrough(settings_.overlay.click_through);
        }

        if (hotkeys_changed)
            ApplyHotkeys();

        if (settings_.system.language != before.system.language)
            ApplyLanguage();
    }
}
