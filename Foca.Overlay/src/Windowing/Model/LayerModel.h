#pragma once

#include <optional>
#include <unordered_map>
#include <unordered_set>

#include <Windows.h>

#include "Types.h"


namespace Foca::Windowing
{
    /*
     * The layer "plan": which windows belong to which layer.
     *
     * Pure data. No OS calls, no logging, no locking, no asserts.
     * Every mutation goes through DetachWindow(), so the two maps can
     * never drift apart.
     *
     * Invariants (enforced here and nowhere else):
     *  1. A window belongs to at most one layer.
     *  2. A layer is never empty (it is erased with its last window).
     *
     * Layer ids are NOT stable handles: they disappear when the layer's
     * last window leaves or when the layer is merged away. Mutators
     * therefore report failure instead of asserting.
     */
    class LayerModel
    {
    public:
        using LayerMap = std::unordered_map<LayerId, std::unordered_set<HWND>>;

        /// @brief Puts hwnd alone in a brand new layer, detaching it from
        /// its current layer first (which is erased if it becomes empty).
        LayerId AssignToNewLayer(HWND hwnd);

        /// @brief Like AssignToNewLayer, but does nothing if hwnd is already
        /// alone in its layer.
        /// @return The layer hwnd is in afterwards, or nullopt if hwnd is unknown.
        std::optional<LayerId> PopToNewLayer(HWND hwnd);

        /// @brief Moves hwnd into an existing layer. Erases hwnd's old layer
        /// if it becomes empty.
        /// @return false if the target layer does not exist.
        bool MoveToLayer(HWND hwnd, LayerId target_layer_id);

        /// @brief Moves every window of the source layer into the destination
        /// layer, then erases the source layer.
        /// @return false if either layer is missing or both are the same.
        bool MergeLayers(LayerId source_layer_id, LayerId destination_layer_id);

        /// @return true if hwnd was in a layer.
        bool RemoveWindow(HWND hwnd);

        bool ContainsWindow(HWND hwnd) const;
        bool HasLayer(LayerId layer_id) const;
        std::optional<LayerId> LayerOf(HWND hwnd) const;

        /// @return nullptr if the layer does not exist.
        const std::unordered_set<HWND>* WindowsOf(LayerId layer_id) const;

        const LayerMap& Layers() const;

    private:
        /// @brief The ONLY place that removes a window from a layer and
        /// prunes the layer if it becomes empty.
        void DetachWindow(HWND hwnd);

        /// @brief Finds the smallest available layer ID.
        LayerId NextAvailableLayerId() const;

    private:
        LayerMap layer_windows_;
        std::unordered_map<HWND, LayerId> window_to_layer_;

        LayerId next_layer_id_ = 0;
    };
}
