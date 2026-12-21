#include "pch.h"
#include "WindowManager.h"

#include <algorithm>
#include <string>

#include "Core/Log.h"
#include "Core/Assert.h"
#include "Core/Strings.h"

#include "Windowing/Model/Types.h"
#include "Windowing/Model/WindowInfo.h"
#include "Windowing/Tracking/WindowMonitor.h"
#include "Windowing/Win32/Win32WindowSystem.h"


namespace Foca::Windowing
{
    WindowManager::WindowManager()
        : WindowManager(std::make_unique<Win32WindowSystem>())
    {
    }

    WindowManager::WindowManager(std::unique_ptr<IWindowSystem> window_system)
        : window_system_(std::move(window_system))
    {
        FOCA_ASSERT(window_system_ != nullptr, "window_system is nullptr.");
    }

    void WindowManager::SetLayersChangedCallback(LayersChangedCallback callback)
    {
        std::lock_guard lock(mutex_);
        on_layers_changed_ = std::move(callback);
    }

    void WindowManager::SetOpenWindowsChangedCallback(OpenWindowsChangedCallback callback)
    {
        std::lock_guard lock(mutex_);
        on_open_windows_changed_ = std::move(callback);
    }



    void WindowManager::Initialize(std::vector<HWND> overlay_hwnds)
    {
        FOCA_LOG_DEBUG("Initializing WindowManager");

        {
            std::lock_guard lock(mutex_);
            overlay_hwnds_ = std::move(overlay_hwnds);
        }

        /*
         * Do NOT hold mutex_ across Initialize()/Start(): Start() enumerates
         * existing windows and invokes OnWindowAdded on this thread.
         */
        FOCA_LOG_DEBUG("window_monitor_.Initalize()");
        window_monitor_.Initialize({
            .on_window_added = std::bind_front(&WindowManager::OnWindowAdded, this),
            .on_window_removed = std::bind_front(&WindowManager::OnWindowRemoved, this),
            .on_window_foreground = std::bind_front(&WindowManager::OnWindowForeground, this),
            .on_window_minimized = std::bind_front(&WindowManager::OnWindowMinimized, this),
            .on_window_moved = std::bind_front(&WindowManager::OnWindowMoved, this),
            .on_z_order_changed = std::bind_front(&WindowManager::OnZOrderChanged, this) });

        FOCA_LOG_DEBUG("window_monitor_.Start()");
        window_monitor_.Start();
        FOCA_LOG_DEBUG("Printing windows after window_monitor_.Start()");
        DebugPrintWindowInfos(window_monitor_.GetTrackedWindows());
    }

    void WindowManager::SetOverlays(std::vector<HWND> overlay_hwnds)
    {
        {
            std::lock_guard lock(mutex_);
            overlay_hwnds_ = std::move(overlay_hwnds);
            misplaced_overlay_hwnds_.clear();
        }

        ApplyFocusedLayerZOrder();
    }

    void WindowManager::Shutdown()
    {
        // Joins the monitor thread, so mutex_ must not be held here.
        window_monitor_.Stop();
    }

    void WindowManager::AddIgnoredWindows(const std::vector<HWND>& hwnds)
    {
        std::lock_guard lock(mutex_);

        for (const auto& hwnd : hwnds)
        {
            ignored_windows_.emplace_back(hwnd);
        }
    }


    /* ================================================================== */
    /*  LEVEL 1: primitives                                                */
    /*  Basic operations on the layer model. Caller holds mutex_.          */
    /* ================================================================== */

    std::optional<LayerId> WindowManager::LayerOfLocked(HWND hwnd) const
    {
        return layer_model_.LayerOf(hwnd);
    }

    bool WindowManager::ContainsWindowLocked(HWND hwnd) const
    {
        return layer_model_.ContainsWindow(hwnd);
    }

    const std::unordered_set<HWND>* WindowManager::WindowsOfLocked(LayerId layer_id) const
    {
        return layer_model_.WindowsOf(layer_id);
    }

    std::unordered_map<LayerId, std::unordered_set<HWND>> WindowManager::AllLayersLocked() const
    {
        return layer_model_.Layers();
    }

    void WindowManager::AssignToNewLayerLocked(HWND hwnd)
    {
        layer_model_.AssignToNewLayer(hwnd);
    }

    void WindowManager::RemoveWindowLocked(HWND hwnd)
    {
        layer_model_.RemoveWindow(hwnd);
    }

    void WindowManager::MergeLayersLocked(LayerId from_layer_id, LayerId into_layer_id)
    {
        layer_model_.MergeLayers(from_layer_id, into_layer_id);
    }

    std::optional<LayerId> WindowManager::PopToNewLayerLocked(HWND hwnd)
    {
        return layer_model_.PopToNewLayer(hwnd);
    }

    bool WindowManager::MoveToLayerLocked(HWND hwnd, LayerId target_layer_id)
    {
        return layer_model_.MoveToLayer(hwnd, target_layer_id);
    }


    /* ================================================================== */
    /*  LEVEL 2: combinations of primitives                                */
    /*  Caller holds mutex_. No notification, no restacking.               */
    /* ================================================================== */

    bool WindowManager::AddWindowLocked(HWND hwnd)
    {
        if (ContainsWindowLocked(hwnd))
        {
            FOCA_LOG_WARN(
                "OnWindowAdded: HWND is already in a layer, keeping it there. HWND={:#x}",
                reinterpret_cast<std::uintptr_t>(hwnd));
            return false;
        }

        AssignToNewLayerLocked(hwnd);
        return true;
    }

    bool WindowManager::MergePreviousLayerIntoFocusedLayerLocked(HWND focused_hwnd, HWND previous_hwnd)
    {
        if (previous_hwnd == nullptr)
        {
            FOCA_LOG_DEBUG("MergePreviousLayerIntoFocusedLayer: Previous window is nullptr.");
            return false;
        }

        const auto focused_layer_id = LayerOfLocked(focused_hwnd);

        if (!focused_layer_id)
        {
            FOCA_LOG_WARN(
                "MergePreviousLayerIntoFocusedLayer: Current window is not associated with any layer. HWND={:#x}",
                reinterpret_cast<std::uintptr_t>(focused_hwnd));
            return false;
        }

        const auto previous_layer_id = LayerOfLocked(previous_hwnd);

        if (!previous_layer_id)
        {
            FOCA_LOG_WARN(
                "MergePreviousLayerIntoFocusedLayer: Previous window is not associated with any layer. HWND={:#x}",
                reinterpret_cast<std::uintptr_t>(previous_hwnd));
            return false;
        }

        if (focused_layer_id == previous_layer_id)
        {
            FOCA_LOG_DEBUG("MergePreviousLayerIntoFocusedLayer: Current layer = previous layer");
            return false;
        }

        /*
         * Different layers:
         *
         * Merge the entire previous layer into the current layer.
         */
        MergeLayersLocked(*previous_layer_id, *focused_layer_id);
        return true;
    }

    std::optional<LayerId> WindowManager::MoveWindowToNewLayerLocked(HWND hwnd)
    {
        if (!hwnd)
        {
            FOCA_ASSERT(false, "MoveWindowToNewLayer: Invalid HWND.");
            return std::nullopt;
        }

        const auto layer_id = PopToNewLayerLocked(hwnd);

        if (!layer_id)
        {
            FOCA_LOG_WARN(
                "MoveWindowToNewLayer: Window is not associated with any layer. HWND={:#x}",
                reinterpret_cast<std::uintptr_t>(hwnd));
        }

        return layer_id;
    }

    bool WindowManager::MoveWindowToExistingLayerLocked(HWND hwnd, LayerId target_layer_id)
    {
        FOCA_ASSERT(hwnd != nullptr, "hwnd is nullptr.");

        const bool moved = MoveToLayerLocked(hwnd, target_layer_id);

        if (!moved)
        {
            FOCA_LOG_WARN(
                "MoveWindowToExistingLayer: The window or layer {} no longer exists. HWND={:#x}",
                target_layer_id,
                reinterpret_cast<std::uintptr_t>(hwnd));
        }

        return moved;
    }

    void WindowManager::SeparateAllWindowsFromLayerLocked(LayerId layer_id)
    {
        // Copy: popping windows out of the layer mutates the set we iterate.
        std::unordered_set<HWND> windows;

        if (const auto* layer_hwnds = WindowsOfLocked(layer_id))
            windows = *layer_hwnds;

        for (const auto window : windows)
        {
            MoveWindowToNewLayerLocked(window);
        }
    }


    /* ================================================================== */
    /*  LEVEL 3: operations                                                */
    /*  Lock -> edit (Level 2) -> unlock -> restack -> NotifyLayersChanged */
    /* ================================================================== */

    /* ---- Public interface: commands ---- */

    void WindowManager::BreakLayer(HWND focused_hwnd, LayerId layer_id)
    {
        {
            std::lock_guard lock(mutex_);

            SeparateAllWindowsFromLayerLocked(layer_id);
        }

        ApplyFocusedLayerZOrder();
        FocusWindow(focused_hwnd); // TODO: maybe not use this

        NotifyLayersChanged();
    }

    void WindowManager::MergePreviousLayerIntoFocusedLayer()
    {
        {
            std::lock_guard lock(mutex_);

            const HWND focused_hwnd = window_monitor_.GetFocusedWindow();
            const HWND previous_hwnd = GetPreviouslyFocusedWindow(focused_hwnd);

            if (!MergePreviousLayerIntoFocusedLayerLocked(focused_hwnd, previous_hwnd))
                return;
        }

        // Keep current focused and place the merged layer above the overlay.
        ApplyFocusedLayerZOrder();

        NotifyLayersChanged();
    }

    void WindowManager::MoveFocusedWindowToNewLayer()
    {
        const auto focus_history = window_monitor_.GetFocusHistory();

        if (focus_history.empty())
            return;

        MoveWindowToNewLayer(focus_history[0]);
    }

    void WindowManager::SeparateAllWindowsFromLayer(LayerId layer_id)
    {
        {
            std::lock_guard lock(mutex_);

            SeparateAllWindowsFromLayerLocked(layer_id);
        }

        NotifyLayersChanged();
    }

    std::optional<LayerId> WindowManager::MoveWindowToNewLayer(HWND hwnd)
    {
        std::optional<LayerId> layer_id;

        {
            std::lock_guard lock(mutex_);

            layer_id = MoveWindowToNewLayerLocked(hwnd);
        }

        if (layer_id)
            NotifyLayersChanged();

        return layer_id;
    }

    bool WindowManager::MoveWindowToExistingLayer(HWND hwnd, LayerId target_layer_id)
    {
        std::vector<HWND> joining{ hwnd };

        {
            std::lock_guard lock(mutex_);

            if (const auto* layer_hwnds = layer_model_.WindowsOf(target_layer_id))
                joining.insert(joining.end(), layer_hwnds->begin(), layer_hwnds->end());
        }

        // The overlay can't move the windows of a program that runs as administrator, so such a
        // window couldn't come forward with the rest of its layer.
        if (std::ranges::any_of(joining, RunsAsAdministrator))
        {
            FOCA_LOG_INFO("MoveWindowToExistingLayer: A window of a program that runs as administrator can't be in a layer.");
            return false;
        }

        bool moved = false;

        {
            std::lock_guard lock(mutex_);

            moved = MoveWindowToExistingLayerLocked(hwnd, target_layer_id);
        }

        if (moved)
            NotifyLayersChanged();

        return moved;
    }

    void WindowManager::ApplyFocusedLayerZOrder()
    {
        RestackScreens(Screens::All);
    }

    void WindowManager::FocusWindow(HWND hwnd) const
    {
        window_system_->FocusWindow(hwnd);
    }

    /* ---- Public interface: queries ---- */

    const WindowMonitor& WindowManager::GetWindowMonitor() const
    {
        return window_monitor_;
    }

    HWND WindowManager::GetPreviouslyFocusedWindow(HWND hwnd) const
    {
        const auto focus_history = window_monitor_.GetFocusHistory();

        const auto it = std::find(focus_history.begin(), focus_history.end(), hwnd);

        if (it == focus_history.end() || std::next(it) == focus_history.end())
            return nullptr;

        return *std::next(it);
    }

    HWND WindowManager::GetFocusedWindow() const
    {
        return window_monitor_.GetFocusedWindow();
    }

    bool WindowManager::HasOpenWindowOnScreenOf(HWND hwnd) const
    {
        const HMONITOR screen = window_system_->GetScreen(hwnd);

        return std::ranges::any_of(
            window_monitor_.GetTrackedWindows(),
            [&](const WindowInfo& window) { return !window.minimized && window_system_->GetScreen(window.hwnd) == screen; });
    }

    HWND WindowManager::GetLastUsedWindowOnScreenOf(HWND hwnd) const
    {
        return FindLastUsedWindow(
            GetWindowsByUse(),
            GetScreenOf(),
            window_system_->GetScreen(hwnd));
    }

    bool WindowManager::AreOnSameScreen(HWND a, HWND b) const
    {
        return window_system_->GetScreen(a) == window_system_->GetScreen(b);
    }

    std::vector<Screen> WindowManager::GetScreens() const
    {
        return window_system_->GetScreens();
    }

    std::optional<LayerId> WindowManager::GetWindowLayerId(HWND hwnd) const
    {
        std::lock_guard lock(mutex_);

        return LayerOfLocked(hwnd);
    }

    std::optional<LayerId> WindowManager::GetFocusedLayerId() const
    {
        return GetWindowLayerId(window_monitor_.GetFocusedWindow());
    }

    std::vector<LayerId> WindowManager::GetLayerIdsInZOrder() const
    {
        std::vector<LayerId> layer_ids;

        const LayersSnapshot snapshot = GetLayersSnapshot();

        layer_ids.reserve(snapshot.layers_top_to_bottom.size());

        for (const LayerView& layer : snapshot.layers_top_to_bottom)
            layer_ids.push_back(layer.id);

        return layer_ids;
    }

    std::unordered_set<HWND> WindowManager::GetLayerWindows(LayerId layer_id) const
    {
        std::lock_guard lock(mutex_);

        const auto* layer_hwnds = WindowsOfLocked(layer_id);

        if (!layer_hwnds)
            return {};

        return *layer_hwnds;
    }

    std::vector<HWND> WindowManager::GetLayerWindowsInZOrder(LayerId layer_id) const
    {
        std::lock_guard lock(mutex_);

        return ListLayerWindowsInZOrder(
            layer_model_,
            SnapshotTrackedWindowsInZOrder(),
            layer_id);
    }

    std::unordered_map<LayerId, std::unordered_set<HWND>>
        WindowManager::GetAllLayers() const
    {
        std::lock_guard lock(mutex_);

        return AllLayersLocked();
    }

    bool WindowManager::LayerContainsWindow(LayerId layer_id, HWND hwnd) const
    {
        std::lock_guard lock(mutex_);

        const auto* layer_hwnds = WindowsOfLocked(layer_id);

        return layer_hwnds && layer_hwnds->contains(hwnd);
    }

    LayersSnapshot WindowManager::GetLayersSnapshot() const
    {
        std::lock_guard lock(mutex_);

        LayersSnapshot snapshot = BuildLayersSnapshot(
            layer_model_,
            SnapshotTrackedWindowsInZOrder());

        snapshot.focused_hwnd = window_monitor_.GetFocusedWindow();

        return snapshot;
    }

    /* ---- Monitor callbacks (run on the monitor thread, or on the thread ---- */
    /* ---- calling Initialize() for the initial enumeration)               ---- */

    void WindowManager::OnWindowAdded(const WindowInfo& window_info)
    {
        {
            std::lock_guard lock(mutex_);

            FOCA_ASSERT(!IsOverlayWindowLocked(window_info.hwnd), "OnWindowAdded: Received the overlay HWND.");

            if (!AddWindowLocked(window_info.hwnd))
                return;
        }

        NotifyLayersChanged();
        NotifyOpenWindowsChanged();

        // Dont do this because not all newly opened windows should be brought to foreground.
        // ApplyFocusedLayerZOrder();
    }

    void WindowManager::OnWindowRemoved(HWND hwnd)
    {
        {
            std::lock_guard lock(mutex_);

            RemoveWindowLocked(hwnd);
        }

        // Closing the last used window of another screen causes no foreground event.
        RestackScreens(Screens::AllButFocused);

        NotifyLayersChanged();
        NotifyOpenWindowsChanged();
    }

    void WindowManager::OnWindowMinimized(HWND /*hwnd*/, bool minimized)
    {
        // Restoring a window that still counts as focused causes no foreground event,
        // so put the overlay back below its layer here.
        //
        // When minimizing, only the other screens need an update: this screen gets one from the
        // foreground event that follows.
        RestackScreens(minimized ? Screens::AllButFocused : Screens::All);

        NotifyOpenWindowsChanged();
    }

    void WindowManager::OnWindowMoved(HWND /*hwnd*/)
    {
        // It can be on another screen now.
        ApplyFocusedLayerZOrder();

        NotifyOpenWindowsChanged();
    }

    void WindowManager::OnZOrderChanged()
    {
        // A Store app, such as Calculator, rises to the top only after the foreground event,
        // which leaves the overlay where it was then. Our own restacking causes this event
        // too, but finds everything in order.
        RestackScreens(Screens::OutOfOrder);
    }

    void WindowManager::OnWindowForeground(const WindowInfo& window_info)
    {
        if (IsOverlayWindow(window_info.hwnd))
            return;

        FOCA_LOG_DEBUG("OnWindowForeground: New window:");
        DebugPrintWindowInfo(window_info);

        const auto layer_id = GetWindowLayerId(window_info.hwnd);

        if (!layer_id)
            FOCA_LOG_ERROR("WINDOW WITHOUT LAYER LEAKED INSIDE OnWindowForeground.");

        FOCA_LOG_DEBUG(
            "Layer={} hwnd={:#x} IsUserFacingWindow={} tracked={}, root={:#x}, owner={:#x}",
            layer_id ? std::to_string(*layer_id) : std::string("<none>"),
            reinterpret_cast<std::uintptr_t>(window_info.hwnd),
            window_monitor_.IsUserFacingWindow(window_info.hwnd),
            window_monitor_.IsTrackedWindow(window_info.hwnd),
            reinterpret_cast<std::uintptr_t>(::GetAncestor(window_info.hwnd, GA_ROOT)),
            reinterpret_cast<std::uintptr_t>(::GetWindow(window_info.hwnd, GW_OWNER)));

        FOCA_LOG_DEBUG("");

        ApplyFocusedLayerZOrder();

        NotifyLayersChanged();
        NotifyOpenWindowsChanged(); // The window can have moved to another screen without us noticing.
    }


    /* ================================================================== */
    /*  Notification                                                       */
    /* ================================================================== */

    void WindowManager::NotifyLayersChanged() const
    {
        FOCA_LOG_DEBUG("NotifyLayersChanged fired");

        LayersChangedCallback callback;
        {
            std::lock_guard lock(mutex_);
            callback = on_layers_changed_;
        }

        // Called without the lock: the callback reads the layers.
        if (callback)
            callback();
    }

    void WindowManager::NotifyOpenWindowsChanged() const
    {
        OpenWindowsChangedCallback callback;
        {
            std::lock_guard lock(mutex_);
            callback = on_open_windows_changed_;
        }

        if (callback)
            callback();
    }


    /* ================================================================== */
    /*  Plan -> apply (z-order)                                            */
    /* ================================================================== */

    void WindowManager::RestackScreens(Screens screens)
    {
        std::vector<std::vector<HWND>> plans;

        {
            std::lock_guard lock(mutex_);

            std::vector<HWND> z_order;

            for (const HWND hwnd : window_system_->GetTopLevelWindowsTopToBottom())
            {
                if (window_monitor_.IsTrackedWindow(hwnd) || IsOverlayWindowLocked(hwnd))
                    z_order.push_back(hwnd);
            }

            plans = PlanScreens(
                layer_model_,
                z_order,
                overlay_hwnds_,
                GetWindowsByUse(),
                GetScreenOf(),
                screens);
        }

        const auto place_after = [this](HWND hwnd, HWND insert_after_hwnd)
            {
                return window_system_->PlaceWindowAfter(hwnd, insert_after_hwnd);
            };

        bool placement_changed = false;

        for (const auto& plan : plans)
        {
            const bool placed = ApplyZOrderPlan(plan, place_after);
            const HWND overlay = plan.back();

            std::lock_guard lock(mutex_);

            const bool was_placed = std::ranges::find(misplaced_overlay_hwnds_, overlay) == misplaced_overlay_hwnds_.end();

            if (placed == was_placed)
                continue;

            if (placed)
                std::erase(misplaced_overlay_hwnds_, overlay);
            else
                misplaced_overlay_hwnds_.push_back(overlay);

            placement_changed = true;

            FOCA_LOG_INFO(
                placed
                    ? "The overlay of a screen is below the focused window again."
                    : "The overlay of a screen can't go below the focused window. Not dimming that screen.");
        }

        // The overlay is hidden while it can't go below the focused window, instead of
        // staying below the window that had the focus before.
        if (placement_changed)
            NotifyOpenWindowsChanged();
    }

    bool WindowManager::IsOverlayPlaced(HWND overlay_hwnd) const
    {
        std::lock_guard lock(mutex_);

        return std::ranges::find(misplaced_overlay_hwnds_, overlay_hwnd) == misplaced_overlay_hwnds_.end();
    }

    ScreenOf WindowManager::GetScreenOf() const
    {
        return [this](HWND hwnd) { return window_system_->GetScreen(hwnd); };
    }

    std::vector<HWND> WindowManager::GetWindowsByUse() const
    {
        auto windows = window_system_->GetTopLevelWindowsTopToBottom();
        std::erase_if(windows, [this](HWND hwnd) { return !window_monitor_.IsOpenWindow(hwnd); });

        return OrderByUse(window_monitor_.GetUsedWindows(), windows);
    }

    std::vector<HWND> WindowManager::SnapshotTrackedWindowsInZOrder() const
    {
        std::vector<HWND> tracked_hwnds;

        for (const HWND hwnd : window_system_->GetTopLevelWindowsTopToBottom())
        {
            if (window_monitor_.IsTrackedWindow(hwnd))
                tracked_hwnds.push_back(hwnd);
        }

        return tracked_hwnds;
    }

    bool WindowManager::IsOverlayWindow(HWND hwnd) const
    {
        std::lock_guard lock(mutex_);

        return IsOverlayWindowLocked(hwnd);
    }

    bool WindowManager::IsOverlayWindowLocked(HWND hwnd) const
    {
        return std::ranges::find(overlay_hwnds_, hwnd) != overlay_hwnds_.end();
    }


    /* ================================================================== */
    /*  Debug                                                              */
    /* ================================================================== */

    void WindowManager::DebugPrintWindowInfos(const std::vector<WindowInfo>& window_infos) const
    {
        for (const auto& window_info : window_infos)
        {
            DebugPrintWindowInfo(window_info);
        }
    }

    void WindowManager::DebugPrintWindowInfo(const WindowInfo& window_info) const
    {
        const auto layer_id = GetWindowLayerId(window_info.hwnd);

        FOCA_LOG_DEBUG(
            "L: {} WindowInfo: hwnd={}, title='{}', processId={}, className='{}', executablePath='{}'",
            layer_id ? std::to_string(static_cast<uint64_t>(*layer_id)) : std::string("<none>"),
            static_cast<void*>(window_info.hwnd),
            Core::Strings::WideToUtf8(window_info.title),
            window_info.process_id,
            Core::Strings::WideToUtf8(window_info.class_name),
            Core::Strings::WideToUtf8(window_info.executable_path)
        );
    }
}
