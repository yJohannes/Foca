#pragma once

#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "Windowing/IWindowSystem.h"
#include "Windowing/Model/LayerModel.h"
#include "Windowing/Model/Types.h"
#include "Windowing/Tracking/WindowMonitor.h"
#include "Windowing/Policy/ScreenPlanner.h"
#include "Windowing/Policy/ZOrderPlanner.h"


namespace Foca::Windowing
{
    /*
     * Thin coordinator. It owns the lock and wires four parts together:
     *
     *   WindowMonitor events ─┐
     *   Hotkey / mouse calls ─┴─► WindowManager ─┬─► LayerModel     (layer plan: pure data + invariants)
     *                                            ├─► ZOrderPlanner  (pure functions: plan -> z-order)
     *                                            ├─► ScreenPlanner  (the same, for each screen)
     *                                            └─► IWindowSystem  (Win32 adapter)
     *
     * Internal structure of the layer operations (three levels):
     *
     *   Level 1  Primitives   Basic single-step operations on the layer model:
     *                         add, remove, merge, pop, move, lookup.
     *                         Named *Locked. Caller holds mutex_. No logging
     *                         policy, no notification, no restacking.
     *
     *   Level 2  Combinations Functions that combine primitives into one
     *                         meaningful edit (validate, log, merge, separate
     *                         all...). Named *Locked. Caller holds mutex_.
     *                         Never notify, never restack.
     *
     *   Level 3  Operations   Public interface functions and monitor
     *                         callbacks. They take mutex_, call Level 2,
     *                         release mutex_, restack if needed (outside the
     *                         lock) and END with NotifyLayersChanged() when
     *                         the layer structure changed.
     *
     * A function may only call functions of its own level or below, so a
     * Level 3 function is never called from Level 1/2 (no double locking,
     * no double notification).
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
        using OpenWindowsChangedCallback = std::function<void()>;
        using WindowFocusedCallback = std::function<void(HWND)>;

        WindowManager();

        /// @brief For tests: inject a fake window system.
        explicit WindowManager(std::unique_ptr<IWindowSystem> window_system);

        /// Can be set at any time. Called WITHOUT mutex_ held, on whichever thread caused the change.
        void SetLayersChangedCallback(LayersChangedCallback callback);

        /// Called when HasOpenWindowOnScreenOf() may have changed. Same rules as SetLayersChangedCallback().
        void SetOpenWindowsChangedCallback(OpenWindowsChangedCallback callback);

        /// Called after a tracked window got the focus and the overlays were restacked.
        /// Same rules as SetLayersChangedCallback().
        void SetWindowFocusedCallback(WindowFocusedCallback callback);

        /// @param overlay_hwnds One for each screen to dim. Which screen it is for depends on where
        /// the overlay is.
        void Initialize(std::vector<HWND> overlay_hwnds);

        /// @brief Replaces the overlays, for example when a screen was connected.
        void SetOverlays(std::vector<HWND> overlay_hwnds);

        /// Stops the window events. No callbacks run after this returns.
        void Shutdown();

        /// @brief Appends the given windows to the ignored windows list.
        void AddIgnoredWindows(const std::vector<HWND>& hwnds);

        /* ------------------------------------------------------------------ */
        /*  Level 3: operations (public interface)                            */
        /* ------------------------------------------------------------------ */

        /**
         * @brief Move all windows in a layer to their own layers.
         *
         * @param focused_hwnd Window in the layer that gets focused. Can be `nullptr`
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

        /// @brief Puts every overlay below the layer of the last used window on its screen.
        void ApplyFocusedLayerZOrder();

        /**
         * @brief Focuses a window without immediately updating internal state.
         *        The Windows event hook will catch it for updating.
         */
        void FocusWindow(HWND hwnd) const;

        const WindowMonitor& GetWindowMonitor() const;

        /// @brief Get the window that was focused before `hwnd`.
        HWND GetPreviouslyFocusedWindow(HWND hwnd) const;
        HWND GetFocusedWindow() const;

        /// @return false if the overlay couldn't go below the windows it lights, which happens when
        /// the focused window runs as administrator.
        bool IsOverlayPlaced(HWND overlay_hwnd) const;

        /// @return false if the screen that `hwnd` is on has no windows, or all of them are minimized.
        bool HasOpenWindowOnScreenOf(HWND hwnd) const;

        /// @brief The last used window on the screen that `hwnd` is on, which isn't dimmed.
        /// With one screen this is the focused window. Can be nullptr.
        HWND GetLastUsedWindowOnScreenOf(HWND hwnd) const;

        bool AreOnSameScreen(HWND a, HWND b) const;

        std::vector<Screen> GetScreens() const;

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
        /* ------------------------------------------------------------------ */
        /*  Level 3: operations (monitor callbacks)                            */
        /* ------------------------------------------------------------------ */

        void OnWindowAdded(const WindowInfo& window_info);
        void OnWindowRemoved(HWND hwnd);
        void OnWindowForeground(const WindowInfo& window_info);
        void OnWindowMinimized(HWND hwnd, bool minimized);
        void OnWindowMoved(HWND hwnd);
        void OnZOrderChanged();

        /* ------------------------------------------------------------------ */
        /*  Level 2: combinations of primitives. Caller must hold mutex_.      */
        /* ------------------------------------------------------------------ */

        /// @brief Put a newly seen window into its own layer.
        /// @return false (and changes nothing) if the window is already in a layer.
        bool AddWindowLocked(HWND hwnd);

        /// @brief Merge the layer of `previous_hwnd` into the layer of `focused_hwnd`.
        /// @return true if layers were merged, false if there was nothing to merge
        /// (missing window, window without layer, or both already in the same layer).
        bool MergePreviousLayerIntoFocusedLayerLocked(HWND focused_hwnd, HWND previous_hwnd);

        /// @brief Pop `hwnd` into a new layer of its own. Logs if the window has no layer.
        std::optional<LayerId> MoveWindowToNewLayerLocked(HWND hwnd);

        /// @brief Move `hwnd` into an existing layer. Logs if that layer is gone.
        bool MoveWindowToExistingLayerLocked(HWND hwnd, LayerId target_layer_id);

        /// @brief Give every window of the layer its own layer.
        void SeparateAllWindowsFromLayerLocked(LayerId layer_id);

        /* ------------------------------------------------------------------ */
        /*  Level 1: primitives on the layer model. Caller must hold mutex_.   */
        /* ------------------------------------------------------------------ */

        std::optional<LayerId> LayerOfLocked(HWND hwnd) const;
        bool ContainsWindowLocked(HWND hwnd) const;
        const std::unordered_set<HWND>* WindowsOfLocked(LayerId layer_id) const;
        std::unordered_map<LayerId, std::unordered_set<HWND>> AllLayersLocked() const;

        void AssignToNewLayerLocked(HWND hwnd);
        void RemoveWindowLocked(HWND hwnd);
        void MergeLayersLocked(LayerId from_layer_id, LayerId into_layer_id);
        std::optional<LayerId> PopToNewLayerLocked(HWND hwnd);
        bool MoveToLayerLocked(HWND hwnd, LayerId target_layer_id);

        /* ------------------------------------------------------------------ */
        /*  Notification, z-order (not layer operations; unchanged logic)      */
        /* ------------------------------------------------------------------ */

        void NotifyLayersChanged() const;   // call only while NOT holding mutex_
        void NotifyOpenWindowsChanged() const;   // call only while NOT holding mutex_

        /// @brief Locks internally. Call WITHOUT mutex_ held.
        void RestackScreens(Screens screens);

        /// @brief Tracked windows in current OS z-order, topmost first.
        /// Caller must hold mutex_.
        std::vector<HWND> SnapshotTrackedWindowsInZOrder() const;

        ScreenOf GetScreenOf() const;

        /// @brief See OrderByUse().
        std::vector<HWND> GetWindowsByUse() const;

        bool IsOverlayWindow(HWND hwnd) const;   // locks internally
        bool IsOverlayWindowLocked(HWND hwnd) const;   // caller must hold mutex_

        void DebugPrintWindowInfos(const std::vector<WindowInfo>& window_infos) const;
        void DebugPrintWindowInfo(const WindowInfo& window_info) const;

    private:

        mutable std::mutex mutex_;
        std::vector<HWND> overlay_hwnds_;
        std::vector<HWND> misplaced_overlay_hwnds_;

        LayersChangedCallback on_layers_changed_;
        OpenWindowsChangedCallback on_open_windows_changed_;
        WindowFocusedCallback on_window_focused_;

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
