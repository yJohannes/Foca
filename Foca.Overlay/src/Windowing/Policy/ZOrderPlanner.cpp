#include "pch.h"
#include "ZOrderPlanner.h"

#include "Windowing/Model/LayerModel.h"


namespace Foca::Windowing
{
    std::vector<HWND> PlanFocusedLayerZOrder(
        const LayerModel& model,
        std::span<const HWND> os_z_order,
        HWND focused_hwnd,
        HWND overlay_hwnd)
    {
        std::vector<HWND> z_ordered_hwnds;

        const auto layer_id = model.LayerOf(focused_hwnd);

        if (!layer_id)
            return z_ordered_hwnds;

        const auto* layer_hwnds = model.WindowsOf(*layer_id);

        if (!layer_hwnds)
            return z_ordered_hwnds;

        for (const HWND hwnd : os_z_order)
        {
            // Skip minimized windows
            if (layer_hwnds->contains(hwnd))
            // if (layer_hwnds->contains(hwnd) && !::IsIconic(hwnd))
                z_ordered_hwnds.push_back(hwnd);
        }

        if (z_ordered_hwnds.empty())
            return z_ordered_hwnds;

        /*
         * Ensure the focused window is the top of its layer.
         */
        std::erase(z_ordered_hwnds, focused_hwnd);
        z_ordered_hwnds.insert(z_ordered_hwnds.begin(), focused_hwnd);

        /*
         * Overlay goes immediately below the entire layer.
         */
        z_ordered_hwnds.push_back(overlay_hwnd);

        return z_ordered_hwnds;
    }

    std::vector<HWND> ListLayerWindowsInZOrder(
        const LayerModel& model,
        std::span<const HWND> os_z_order,
        LayerId layer_id)
    {
        std::vector<HWND> layer_hwnds;

        const auto* layer_windows = model.WindowsOf(layer_id);

        if (!layer_windows)
            return layer_hwnds;

        layer_hwnds.reserve(layer_windows->size());

        for (const HWND hwnd : os_z_order)
        {
            if (layer_windows->contains(hwnd))
                layer_hwnds.push_back(hwnd);
        }

        return layer_hwnds;
    }

    LayersSnapshot BuildLayersSnapshot(
        const LayerModel& model,
        std::span<const HWND> os_z_order)
    {
        LayersSnapshot snapshot;
        std::unordered_map<LayerId, std::size_t> layer_index;

        for (const HWND hwnd : os_z_order)
        {
            // A window the monitor tracks but the model doesn't know yet
            // (event still in flight) is simply not part of any layer.
            const auto layer_id = model.LayerOf(hwnd);

            if (!layer_id)
                continue;

            const auto [it, inserted] = layer_index.try_emplace(
                *layer_id,
                snapshot.layers_top_to_bottom.size());

            if (inserted)
                snapshot.layers_top_to_bottom.push_back(LayerView{ *layer_id, {} });

            snapshot.layers_top_to_bottom[it->second].windows_top_to_bottom.push_back(hwnd);
        }

        return snapshot;
    }
}
