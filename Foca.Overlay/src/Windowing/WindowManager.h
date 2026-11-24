#pragma once

#include <mutex>
#include <unordered_map>
#include <unordered_set>
#include <optional>

#include "Types.h"
#include "WindowMonitor.h"


namespace Foca::Windowing
{
    /*
     * The purpose of this class is to manage windows and layers
     * and modify their Z-order using the optimal `SetWindowPos`
     * function calls.
     */
    class WindowManager
    {
    public:
        WindowManager();
        void Initialize(HWND overlay_hwnd);

        /// @brief Appends the given windows to the ignored windows list.
        void AddIgnoredWindows(const std::vector<HWND>& hwnds);
        void JoinWindows(HWND window_to_join, HWND target_window);
        void MergePreviousLayerIntoFocusedLayer();
        void MoveFocusedWindowToNewLayer();

        /// @brief Pop the specified window from its current layer and create a new layer for it.
        void MoveWindowToNewLayer(HWND hwnd);

        /// @brief Move hwnd to an existing layer.
        /// Deletes the old layer if it becomes empty.
        void MoveWindowToExistingLayer(HWND hwnd, LayerId target_layer_id);
        void ApplyFocusedLayerZOrder();

        void FocusWindow(HWND hwnd) const;

        const WindowMonitor& GetWindowMonitor() const;

        /// @brief Get the window that was focused before `hwnd`.
        HWND GetPreviouslyFocusedWindow(HWND hwnd) const;
        HWND GetFocusedWindow() const;

        std::optional<LayerId> GetWindowLayerId(HWND hwnd) const;
        std::optional<LayerId> GetFocusedLayerId() const;
        std::vector<LayerId> GetLayerIdsInZOrder() const;
        std::unordered_set<HWND> GetLayerWindows(LayerId layer_id) const;
        std::vector<HWND> GetLayerWindowsInZOrder(LayerId layer_id) const;
        std::unordered_map<LayerId, std::unordered_set<HWND>> GetAllLayers() const;

        bool LayerContainsWindow(LayerId layer_id, HWND hwnd) const;

    private:
        void PlaceWindowAfter(HWND hwnd, HWND insert_after_hwnd) const;

        void OnWindowAdded(const WindowInfo& window_info);
        void OnWindowRemoved(HWND hwnd);
        void OnWindowForeground(const WindowInfo& window_info);

        void RefreshWindowsInZOrder();
        void ApplyLayerZOrder(HWND focused_hwnd);

        std::vector<HWND> BuildFocusedLayerZOrder(HWND focused_hwnd);

        /// @brief Move hwnd to a newly created layer.
        /// Removes hwnd from its current layer and deletes the old layer if empty.
        /// @return The ID of the newly created layer.
        LayerId CreateLayerForWindow(HWND hwnd);
        void DeleteEmptyLayer(LayerId layer_id);

        /// @brief Move all windows of source layer into destination layer, then erase source layer.
        void MergeLayers(LayerId source_layer_id, LayerId destination_layer_id);

        void DebugPrintWindowInfos(const std::vector<WindowInfo>& window_infos) const;
        void DebugPrintWindowInfo(const WindowInfo& window_info) const;
    private:
        std::mutex mutex_;
        HWND overlay_hwnd_ = nullptr;
        WindowMonitor window_monitor_;

        std::vector<HWND> ignored_windows_;
        std::vector<WindowInfo> windows_in_z_order_;
        std::unordered_map<LayerId, std::unordered_set<HWND>> layer_windows_;
        std::unordered_map<HWND, LayerId> window_to_layer_;

        LayerId next_layer_id_ = 0;
    };
}

// #pragma once

// #include <mutex>
// #include <unordered_map>
// #include <unordered_set>
// #include <optional>

// #include "Windowing/Core/Types.h"
// #include "Windowing/WindowMonitor.h"
// #include "Windowing/ProcessBlacklist.h"


// namespace Foca::Windowing
// {
//     /*
//      * The purpose of this class is to manage windows and layers
//      * and modify their Z-order using the optimal `SetWindowPos`
//      * function calls.
//      */
//     class WindowManager
//     {
//     public:
//         WindowManager();
//         void Initialize(HWND hwndOverlay);

//         void SetIgnoredWindows(const std::vector<HWND>& hwnds);
//         void JoinWindows(HWND joinHwnd, HWND toHwnd);
//         void JoinPreviousWindow();
//         void PopFocusedWindow();

//         /// @brief Pop the specified window from its current layer and create a new layer for it.
//         void PopWindow(HWND hwnd);

//         /// @brief Move hwnd to an existing layer.
//         /// Deletes the old layer if it becomes empty.
//         void SetLayer(HWND hwnd, LayerId newLayer);
//         void UpdateZOrder();

//         const WindowMonitor& GetWindowMonitor() const;

//         /// @brief Get the window that was focused before `hwnd`.
//         HWND GetPreviousWindow(HWND hwnd) const;

//         std::optional<LayerId> GetLayerId(HWND hwnd) const;
//         std::optional<LayerId> GetFocusedLayerId() const;
//         std::vector<LayerId> GetLayerIdsInZOrder() const;
//         std::vector<HWND> GetLayerWindowsInZOrder(LayerId id) const;
//         std::unordered_map<LayerId, std::unordered_set<HWND>> GetLayers() const;

//     private:
//         void SetZOrder(HWND hwnd, HWND insertAfter) const;

//         void WindowAddedCb(const WindowMonitor::WindowInfo& wi);
//         void WindowRemovedCb(HWND hwnd);
//         void WindowForegroundCb(const WindowMonitor::WindowInfo& wi);

//         void UpdateWindowsZOrder();
//         void UpdateLayerZOrder(HWND focused);

//         std::vector<HWND> BuildLayerZOrder(HWND focused);

//         LayerId NewLayer(HWND hwnd);
//         void DeleteLayer(LayerId id);

//         /// @brief Move hwnd to a newly created layer.
//         /// Removes hwnd from its current layer and deletes the old layer if empty.
//         /// @return The ID of the newly created layer.
//         // LayerId PopToNewLayer(HWND hwnd);

//         void MergeLayers(LayerId fromId, LayerId intoId);

//         void DebugPrintInfoVector(const std::vector<WindowMonitor::WindowInfo>& wiv) const;
//         void DebugPrintInfo(const WindowMonitor::WindowInfo& wi) const;
//     private:
//         std::mutex m_mutex;
//         HWND m_hwndOverlay = nullptr;
//         WindowMonitor m_wmon;
//         ProcessBlacklist m_pbl;

//         std::vector<HWND> m_ignoredWindows;
//         std::vector<WindowMonitor::WindowInfo> m_zOrder;
//         std::unordered_map<LayerId, std::unordered_set<HWND>> m_layers;
//         std::unordered_map<HWND, LayerId> m_windowLayers;

//         LayerId m_layerIdCounter = 0;
//     };
// }
