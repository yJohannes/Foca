#pragma once

#include <memory>
#include <mutex>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "IWindowSystem.h"
#include "LayerModel.h"
#include "Types.h"
#include "WindowMonitor.h"
#include "ZOrderPlanner.h"


namespace Foca::Windowing
{
    /*
     * Thin coordinator. It owns the lock and wires four parts together:
     *
     *   WindowMonitor events ─┐
     *   Hotkey / mouse calls ─┴─► WindowManager ─┬─► LayerModel     (layer plan: pure data + invariants)
     *                                            ├─► ZOrderPlanner  (pure functions: plan -> z-order)
     *                                            └─► IWindowSystem  (Win32 adapter)
     *
     * Rules:
     *  - Every public method and every monitor callback takes mutex_.
     *  - The z-order is PLANNED under the lock and APPLIED outside it
     *    (SetWindowPos can send messages to other threads).
     *  - Layer ids are not stable handles. Prefer GetLayersSnapshot() over
     *    "get ids, then query each id", and check the return values of the
     *    Move* methods.
     */
    class WindowManager
    {
    public:
        using LayersChangedCallback = std::function<void()>;

        WindowManager();

        /// @brief For tests: inject a fake window system.
        explicit WindowManager(std::unique_ptr<IWindowSystem> window_system);

        /// Set once, before Initialize(). Called WITHOUT mutex_ held, on whichever thread caused the change.
        void SetLayersChangedCallback(LayersChangedCallback callback);

        void Initialize(HWND overlay_hwnd);

        /// @brief Appends the given windows to the ignored windows list.
        void AddIgnoredWindows(const std::vector<HWND>& hwnds);

        /**
         * @brief Move all windows in a layer to their own layers.
         *
         * @param hwnd Window in the layer that gets focused. Can be `nulltpr`
         * @param layer_id Layer ID to break.
         */
        void BreakLayer(HWND focused_hwnd, LayerId layer_id);

        void MergePreviousLayerIntoFocusedLayer();
        void MoveFocusedWindowToNewLayer();
        void SeparateAllWindowsFromLayer(LayerId layer_id);

        /// @brief Pop the specified window from its current layer and create a new layer for it.
        /// @return The layer the window is in afterwards, or nullopt if the window
        /// is not in any layer. Does not restack; call ApplyFocusedLayerZOrder().
        std::optional<LayerId> MoveWindowToNewLayer(HWND hwnd);

        /// @brief Move hwnd to an existing layer.
        /// Deletes the old layer if it becomes empty.
        /// @return false if the target layer no longer exists.
        bool MoveWindowToExistingLayer(HWND hwnd, LayerId target_layer_id);

        void ApplyFocusedLayerZOrder();

        void FocusWindow(HWND hwnd) const;

        const WindowMonitor& GetWindowMonitor() const;

        /// @brief Get the window that was focused before `hwnd`.
        HWND GetPreviouslyFocusedWindow(HWND hwnd) const;
        HWND GetFocusedWindow() const;

        /*
         * Queries. A window or layer that doesn't exist is a normal answer
         * (nullopt / empty / false), not an assertion.
         */
        std::optional<LayerId> GetWindowLayerId(HWND hwnd) const;
        std::optional<LayerId> GetFocusedLayerId() const;
        std::vector<LayerId> GetLayerIdsInZOrder() const;
        std::unordered_set<HWND> GetLayerWindows(LayerId layer_id) const;
        std::vector<HWND> GetLayerWindowsInZOrder(LayerId layer_id) const;
        std::unordered_map<LayerId, std::unordered_set<HWND>> GetAllLayers() const;
        bool LayerContainsWindow(LayerId layer_id, HWND hwnd) const;

        /// @brief All layers, their windows and the focused window, captured
        /// atomically. Use this instead of GetLayerIdsInZOrder() followed by
        /// GetLayerWindowsInZOrder(id).
        LayersSnapshot GetLayersSnapshot() const;

    private:
        void OnWindowAdded(const WindowInfo& window_info);
        void OnWindowRemoved(HWND hwnd);
        void OnWindowForeground(const WindowInfo& window_info);

        void NotifyLayersChanged() const;   // call only while NOT holding mutex_

        void ApplyLayerZOrder(HWND focused_hwnd);

        /// @brief Tracked windows in current OS z-order, topmost first.
        std::vector<HWND> SnapshotTrackedWindowsInZOrder() const;

        /// @brief Caller must hold mutex_.
        std::vector<HWND> PlanFocusedLayerZOrderLocked(HWND focused_hwnd) const;

        /// @brief Must be called WITHOUT mutex_ held.
        void ApplyZOrderPlan(const std::vector<HWND>& z_order_plan) const;

        void DebugPrintWindowInfos(const std::vector<WindowInfo>& window_infos) const;
        void DebugPrintWindowInfo(const WindowInfo& window_info) const;

    private:

        mutable std::mutex mutex_;
        HWND overlay_hwnd_ = nullptr;

        LayersChangedCallback on_layers_changed_;

        std::vector<HWND> ignored_windows_;
        LayerModel layer_model_;
        std::unique_ptr<IWindowSystem> window_system_;

        /*
         * Must stay the LAST member: its thread calls back into this
         * object, so it has to be stopped before the members above are
         * destroyed.
         */
        WindowMonitor window_monitor_;
    };
}
