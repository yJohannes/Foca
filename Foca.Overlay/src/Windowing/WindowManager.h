#pragma once

#include <mutex>
#include <unordered_map>
#include <unordered_set>
#include <optional>

#include "Windowing/Core/Types.h"
#include "Windowing/WindowMonitor.h"
#include "Windowing/ProcessBlacklist.h"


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

        const WindowMonitor& GetWindowMonitor() const;

        /// @brief Get the window that was focused before `hwnd`.
        HWND GetPreviouslyFocusedWindow(HWND hwnd) const;

        std::optional<LayerId> GetWindowLayerId(HWND hwnd) const;
        std::optional<LayerId> GetFocusedLayerId() const;
        std::vector<LayerId> GetLayerIdsInZOrder() const;
        std::vector<HWND> GetLayerWindowsInZOrder(LayerId layer_id) const;
        std::unordered_map<LayerId, std::unordered_set<HWND>> GetAllLayers() const;

    private:
        void PlaceWindowAfter(HWND hwnd, HWND insert_after_hwnd) const;

        void OnWindowAdded(const WindowMonitor::WindowInfo& window_info);
        void OnWindowRemoved(HWND hwnd);
        void OnWindowForeground(const WindowMonitor::WindowInfo& window_info);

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

        void DebugPrintWindowInfos(const std::vector<WindowMonitor::WindowInfo>& window_infos) const;
        void DebugPrintWindowInfo(const WindowMonitor::WindowInfo& window_info) const;
    private:
        std::mutex mutex_;
        HWND overlay_hwnd_ = nullptr;
        WindowMonitor window_monitor_;
        ProcessBlacklist process_blacklist_;

        std::vector<HWND> ignored_windows_;
        std::vector<WindowMonitor::WindowInfo> windows_in_z_order_;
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
//         void Initialize(HWND hWndOverlay);

//         void SetIgnoredWindows(const std::vector<HWND>& hWnds);
//         void JoinWindows(HWND joinHwnd, HWND toHwnd);
//         void JoinPreviousWindow();
//         void PopFocusedWindow();

//         /// @brief Pop the specified window from its current layer and create a new layer for it.
//         void PopWindow(HWND hWnd);

//         /// @brief Move hWnd to an existing layer.
//         /// Deletes the old layer if it becomes empty.
//         void SetLayer(HWND hWnd, LayerId newLayer);
//         void UpdateZOrder();

//         const WindowMonitor& GetWindowMonitor() const;

//         /// @brief Get the window that was focused before `hWnd`.
//         HWND GetPreviousWindow(HWND hWnd) const;

//         std::optional<LayerId> GetLayerId(HWND hWnd) const;
//         std::optional<LayerId> GetFocusedLayerId() const;
//         std::vector<LayerId> GetLayerIdsInZOrder() const;
//         std::vector<HWND> GetLayerWindowsInZOrder(LayerId id) const;
//         std::unordered_map<LayerId, std::unordered_set<HWND>> GetLayers() const;

//     private:
//         void SetZOrder(HWND hWnd, HWND insertAfter) const;

//         void WindowAddedCb(const WindowMonitor::WindowInfo& wi);
//         void WindowRemovedCb(HWND hWnd);
//         void WindowForegroundCb(const WindowMonitor::WindowInfo& wi);

//         void UpdateWindowsZOrder();
//         void UpdateLayerZOrder(HWND focused);

//         std::vector<HWND> BuildLayerZOrder(HWND focused);

//         LayerId NewLayer(HWND hWnd);
//         void DeleteLayer(LayerId id);

//         /// @brief Move hWnd to a newly created layer.
//         /// Removes hWnd from its current layer and deletes the old layer if empty.
//         /// @return The ID of the newly created layer.
//         // LayerId PopToNewLayer(HWND hWnd);

//         void MergeLayers(LayerId fromId, LayerId intoId);

//         void DebugPrintInfoVector(const std::vector<WindowMonitor::WindowInfo>& wiv) const;
//         void DebugPrintInfo(const WindowMonitor::WindowInfo& wi) const;
//     private:
//         std::mutex m_mutex;
//         HWND m_hWndOverlay = nullptr;
//         WindowMonitor m_wmon;
//         ProcessBlacklist m_pbl;

//         std::vector<HWND> m_ignoredWindows;
//         std::vector<WindowMonitor::WindowInfo> m_zOrder;
//         std::unordered_map<LayerId, std::unordered_set<HWND>> m_layers;
//         std::unordered_map<HWND, LayerId> m_windowLayers;

//         LayerId m_layerIdCounter = 0;
//     };
// }
