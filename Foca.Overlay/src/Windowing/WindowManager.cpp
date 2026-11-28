#include "pch.h"
#include "WindowManager.h"

#include <string>

#include "Core/Log.h"
#include "Core/Assert.h"
#include "Services.h"
#include "Types.h"
#include "Win32WindowSystem.h"
#include "WindowMonitor.h"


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
        on_layers_changed_ = std::move(callback);
    }

    void WindowManager::Initialize(HWND overlay_hwnd)
    {
        FOCA_LOG_DEBUG("Initializing WindowManager");

        {
            std::lock_guard lock(mutex_);
            overlay_hwnd_ = overlay_hwnd;
        }

        /*
         * Do NOT hold mutex_ across Initialize()/Start(): Start() enumerates
         * existing windows and invokes OnWindowAdded on this thread.
         */
        FOCA_LOG_DEBUG("window_monitor_.Initalize()");
        window_monitor_.Initialize({
            .on_window_added = std::bind_front(&WindowManager::OnWindowAdded, this),
            .on_window_removed = std::bind_front(&WindowManager::OnWindowRemoved, this),
            .on_window_foreground = std::bind_front(&WindowManager::OnWindowForeground, this) });

        FOCA_LOG_DEBUG("window_monitor_.Start()");
        window_monitor_.Start();
        FOCA_LOG_DEBUG("Printing windows after window_monitor_.Start()");
        DebugPrintWindowInfos(window_monitor_.GetTrackedWindows());
    }

    void WindowManager::AddIgnoredWindows(const std::vector<HWND>& hwnds)
    {
        std::lock_guard lock(mutex_);

        for (const auto& hwnd : hwnds)
        {
            ignored_windows_.emplace_back(hwnd);
        }
    }


    void WindowManager::BreakLayer(HWND focused_hwnd, LayerId layer_id)
    {
        auto& window_manager = Foca::Services::WindowManager();

        window_manager.SeparateAllWindowsFromLayer(layer_id);
        window_manager.ApplyFocusedLayerZOrder();
        window_manager.FocusWindow(focused_hwnd); // TODO: maybe not use this

        NotifyLayersChanged();
    }

    /* ------------------------------------------------------------------ */
    /*  Commands: edit the layer plan, then restack outside the lock       */
    /* ------------------------------------------------------------------ */

    void WindowManager::MergePreviousLayerIntoFocusedLayer()
    {
        std::vector<HWND> z_order_plan;

        {
            std::lock_guard lock(mutex_);

            const HWND focused_hwnd = window_monitor_.GetFocusedWindow();
            const HWND previous_hwnd = GetPreviouslyFocusedWindow(focused_hwnd);

            if (previous_hwnd == nullptr)
            {
                FOCA_LOG_DEBUG("MergePreviousLayerIntoFocusedLayer: Previous window is nullptr.");
                return;
            }

            const auto focused_layer_id = layer_model_.LayerOf(focused_hwnd);

            if (!focused_layer_id)
            {
                FOCA_LOG_WARN(
                    "MergePreviousLayerIntoFocusedLayer: Current window is not associated with any layer. HWND={:#x}",
                    reinterpret_cast<std::uintptr_t>(focused_hwnd));
                return;
            }

            const auto previous_layer_id = layer_model_.LayerOf(previous_hwnd);

            if (!previous_layer_id)
            {
                FOCA_LOG_WARN(
                    "MergePreviousLayerIntoFocusedLayer: Previous window is not associated with any layer. HWND={:#x}",
                    reinterpret_cast<std::uintptr_t>(previous_hwnd));
                return;
            }

            if (focused_layer_id == previous_layer_id)
            {
                FOCA_LOG_DEBUG("MergePreviousLayerIntoFocusedLayer: Current layer = previous layer");
                return;
            }

            /*
             * Different layers:
             *
             * Merge the entire previous layer into the current layer.
             */
            layer_model_.MergeLayers(*previous_layer_id, *focused_layer_id);

            /*
             * Keep current focused and place the merged layer above
             * the overlay.
             */
            z_order_plan = PlanFocusedLayerZOrderLocked(focused_hwnd);
        }

        ApplyZOrderPlan(z_order_plan);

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
        const auto windows = GetLayerWindows(layer_id);

        for (const auto window : windows)
        {
            MoveWindowToNewLayer(window);
        }

        NotifyLayersChanged();
    }

    std::optional<LayerId> WindowManager::MoveWindowToNewLayer(HWND hwnd)
    {
        if (!hwnd)
        {
            FOCA_ASSERT(false, "MoveWindowToNewLayer: Invalid HWND.");
            return std::nullopt;
        }

        std::lock_guard lock(mutex_);

        const auto layer_id = layer_model_.PopToNewLayer(hwnd);

        if (!layer_id)
        {
            FOCA_LOG_WARN(
                "MoveWindowToNewLayer: Window is not associated with any layer. HWND={:#x}",
                reinterpret_cast<std::uintptr_t>(hwnd));
        }

        return layer_id;
    }

    bool WindowManager::MoveWindowToExistingLayer(HWND hwnd, LayerId target_layer_id)
    {
        FOCA_ASSERT(hwnd != nullptr, "hwnd is nullptr.");

        std::lock_guard lock(mutex_);

        const bool moved = layer_model_.MoveToLayer(hwnd, target_layer_id);

        if (!moved)
        {
            FOCA_LOG_WARN(
                "MoveWindowToExistingLayer: Layer {} no longer exists. HWND={:#x}",
                target_layer_id,
                reinterpret_cast<std::uintptr_t>(hwnd));
        }

        return moved;
    }

    void WindowManager::ApplyFocusedLayerZOrder()
    {
        ApplyLayerZOrder(window_monitor_.GetFocusedWindow());
    }

    void WindowManager::FocusWindow(HWND hwnd) const
    {
        window_system_->FocusWindow(hwnd);
    }

    /* ------------------------------------------------------------------ */
    /*  Queries                                                            */
    /* ------------------------------------------------------------------ */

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

    std::optional<LayerId> WindowManager::GetWindowLayerId(HWND hwnd) const
    {
        std::lock_guard lock(mutex_);

        return layer_model_.LayerOf(hwnd);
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

        const auto* layer_hwnds = layer_model_.WindowsOf(layer_id);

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

        return layer_model_.Layers();
    }

    bool WindowManager::LayerContainsWindow(LayerId layer_id, HWND hwnd) const
    {
        std::lock_guard lock(mutex_);

        const auto* layer_hwnds = layer_model_.WindowsOf(layer_id);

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

    /* ------------------------------------------------------------------ */
    /*  Monitor callbacks (run on the monitor thread, or on the thread      */
    /*  calling Initialize() for the initial enumeration)                   */
    /* ------------------------------------------------------------------ */

    void WindowManager::OnWindowAdded(const WindowInfo& window_info)
    {
        {
            std::lock_guard lock(mutex_);

            FOCA_ASSERT(window_info.hwnd != overlay_hwnd_, "OnWindowAdded: Received the overlay HWND.");

            if (layer_model_.ContainsWindow(window_info.hwnd))
            {
                FOCA_LOG_WARN(
                    "OnWindowAdded: HWND is already in a layer, keeping it there. HWND={:#x}",
                    reinterpret_cast<std::uintptr_t>(window_info.hwnd));
                return;
            }

            layer_model_.AssignToNewLayer(window_info.hwnd);
        }

        NotifyLayersChanged();

        // Dont do this because not all newly opened windows should be brought to foreground.
        // ApplyFocusedLayerZOrder();
    }

    void WindowManager::OnWindowRemoved(HWND hwnd)
    {
        {
            std::lock_guard lock(mutex_);

            layer_model_.RemoveWindow(hwnd);
        }

        NotifyLayersChanged();
    }

    void WindowManager::OnWindowForeground(const WindowInfo& window_info)
    {
        // HWND overlay_hwnd = nullptr;
        // {
        //     std::lock_guard lock(mutex_);
        //     overlay_hwnd = overlay_hwnd_;
        // }

        // if (window_info.hwnd == overlay_hwnd)
        //     return;

        if (window_info.hwnd == overlay_hwnd_)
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

        ApplyLayerZOrder(window_info.hwnd);

        NotifyLayersChanged();
    }


    void WindowManager::NotifyLayersChanged() const
    {
        FOCA_LOG_INFO("NotifyLayersChanged fired");

        if (on_layers_changed_)
            on_layers_changed_();
    }


    /* ------------------------------------------------------------------ */
    /*  Plan -> apply                                                      */
    /* ------------------------------------------------------------------ */

    void WindowManager::ApplyLayerZOrder(HWND focused_hwnd)
    {
        if (focused_hwnd == nullptr)
        {
            FOCA_LOG_DEBUG("ApplyLayerZOrder: focused_hwnd is nullptr.");
            return;
        }

        std::vector<HWND> z_order_plan;
        {
            std::lock_guard lock(mutex_);
            z_order_plan = PlanFocusedLayerZOrderLocked(focused_hwnd);
        }

        ApplyZOrderPlan(z_order_plan);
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

    std::vector<HWND> WindowManager::PlanFocusedLayerZOrderLocked(HWND focused_hwnd) const
    {
        return PlanFocusedLayerZOrder(
            layer_model_,
            SnapshotTrackedWindowsInZOrder(),
            focused_hwnd,
            overlay_hwnd_);
    }

    void WindowManager::ApplyZOrderPlan(const std::vector<HWND>& z_order_plan) const
    {
        /*
         * Top -> bottom.
         */
        for (size_t i = 1; i < z_order_plan.size(); ++i)
            window_system_->PlaceWindowAfter(z_order_plan[i], z_order_plan[i - 1]);
    }

    /* ------------------------------------------------------------------ */
    /*  Debug                                                              */
    /* ------------------------------------------------------------------ */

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
            std::string(window_info.title.begin(), window_info.title.end()),
            window_info.process_id,
            std::string(window_info.class_name.begin(), window_info.class_name.end()),
            std::string(window_info.executable_path.begin(), window_info.executable_path.end())
        );
    }
}
