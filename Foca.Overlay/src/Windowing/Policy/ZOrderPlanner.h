#pragma once

#include <functional>
#include <span>
#include <vector>

#include <Windows.h>

#include "Windowing/Model/LayerModel.h"
#include "Windowing/Model/Types.h"


namespace Foca::Windowing
{
    /*
     * Pure functions: (LayerModel, OS z-order snapshot) -> result.
     *
     * The OS snapshot is an explicit input (top to bottom, tracked windows
     * only), never a hidden cache, so results can't be stale and everything
     * here is testable without a desktop.
     */

    /// @brief The order (top -> bottom) in which the focused window's layer
    /// should be restacked: focused window first, the rest of the layer in
    /// current OS order, and the overlay immediately below the whole layer.
    /// Empty if there is nothing to restack.
    std::vector<HWND> PlanFocusedLayerZOrder(
        const LayerModel& model,
        std::span<const HWND> os_z_order,
        HWND focused_hwnd,
        HWND overlay_hwnd);

    using PlaceWindowAfter = std::function<bool(HWND hwnd, HWND insert_after_hwnd)>;

    /// @brief Restacks the windows of a plan from PlanFocusedLayerZOrder, top to bottom.
    /// A window that can't be moved, such as one of a program that runs as administrator,
    /// is skipped, and the next one goes below the last one that moved.
    /// @return false if the overlay, the last window of the plan, didn't get its place.
    bool ApplyZOrderPlan(std::span<const HWND> plan, const PlaceWindowAfter& place_after);

    /// @brief Windows of one layer, top -> bottom. Empty if the layer doesn't exist.
    std::vector<HWND> ListLayerWindowsInZOrder(
        const LayerModel& model,
        std::span<const HWND> os_z_order,
        LayerId layer_id);

    struct LayerView
    {
        LayerId id{};
        std::vector<HWND> windows_top_to_bottom;
    };

    struct LayersSnapshot
    {
        /// Layers ordered by their topmost window. Layers with no window in
        /// the OS snapshot are omitted.
        std::vector<LayerView> layers_top_to_bottom;

        /// Filled in by the caller (the planner doesn't know about focus).
        HWND focused_hwnd = nullptr;
    };

    /// @brief Every layer and its windows in one consistent view.
    /// Prefer this over calling "list layer ids" and then "list windows of
    /// layer X" separately: layer ids can disappear between those two calls.
    LayersSnapshot BuildLayersSnapshot(
        const LayerModel& model,
        std::span<const HWND> os_z_order);
}
