#include "pch.h"
#include "LayerModel.h"


namespace Foca::Windowing
{
    LayerId LayerModel::AssignToNewLayer(HWND hwnd)
    {
        DetachWindow(hwnd);

        const LayerId new_layer_id = NextAvailableLayerId();

        layer_windows_.emplace(new_layer_id, std::unordered_set<HWND>{ hwnd });
        window_to_layer_[hwnd] = new_layer_id;

        return new_layer_id;
    }

    std::optional<LayerId> LayerModel::PopToNewLayer(HWND hwnd)
    {
        const auto current_layer_id = LayerOf(hwnd);

        if (!current_layer_id)
            return std::nullopt;

        const auto* layer_hwnds = WindowsOf(*current_layer_id);

        // No need to make a new layer.
        if (layer_hwnds && layer_hwnds->size() == 1)
            return current_layer_id;

        return AssignToNewLayer(hwnd);
    }

    bool LayerModel::MoveToLayer(HWND hwnd, LayerId target_layer_id)
    {
        const auto target_it = layer_windows_.find(target_layer_id);

        if (target_it == layer_windows_.end())
            return false;

        const auto current_layer_id = LayerOf(hwnd);

        if (!current_layer_id)
            return false;

        if (current_layer_id == target_layer_id)
            return true;

        // Erasing another layer does not invalidate target_it.
        DetachWindow(hwnd);

        target_it->second.insert(hwnd);
        window_to_layer_[hwnd] = target_layer_id;

        return true;
    }

    bool LayerModel::MergeLayers(LayerId source_layer_id, LayerId destination_layer_id)
    {
        if (source_layer_id == destination_layer_id)
            return false;

        const auto source_it = layer_windows_.find(source_layer_id);
        const auto destination_it = layer_windows_.find(destination_layer_id);

        if (source_it == layer_windows_.end() ||
            destination_it == layer_windows_.end())
        {
            return false;
        }

        for (const HWND hwnd : source_it->second)
        {
            destination_it->second.insert(hwnd);
            window_to_layer_[hwnd] = destination_layer_id;
        }

        layer_windows_.erase(source_it);

        return true;
    }

    bool LayerModel::RemoveWindow(HWND hwnd)
    {
        const bool was_present = window_to_layer_.contains(hwnd);

        DetachWindow(hwnd);

        return was_present;
    }

    bool LayerModel::ContainsWindow(HWND hwnd) const
    {
        return window_to_layer_.contains(hwnd);
    }

    bool LayerModel::HasLayer(LayerId layer_id) const
    {
        return layer_windows_.contains(layer_id);
    }

    std::optional<LayerId> LayerModel::LayerOf(HWND hwnd) const
    {
        const auto it = window_to_layer_.find(hwnd);

        if (it == window_to_layer_.end())
            return std::nullopt;

        return it->second;
    }

    const std::unordered_set<HWND>* LayerModel::WindowsOf(LayerId layer_id) const
    {
        const auto it = layer_windows_.find(layer_id);

        if (it == layer_windows_.end())
            return nullptr;

        return &it->second;
    }

    const LayerModel::LayerMap& LayerModel::Layers() const
    {
        return layer_windows_;
    }

    void LayerModel::DetachWindow(HWND hwnd)
    {
        const auto window_it = window_to_layer_.find(hwnd);

        if (window_it == window_to_layer_.end())
            return;

        const auto layer_it = layer_windows_.find(window_it->second);

        if (layer_it != layer_windows_.end())
        {
            layer_it->second.erase(hwnd);

            if (layer_it->second.empty())
                layer_windows_.erase(layer_it);
        }

        window_to_layer_.erase(window_it);
    }

    LayerId LayerModel::NextAvailableLayerId() const
    {
        LayerId id = 0;

        while (layer_windows_.contains(id))
            ++id;

        return id;
    }
}
