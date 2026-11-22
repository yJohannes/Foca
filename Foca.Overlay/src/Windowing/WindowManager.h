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
        void Initialize(HWND hWndOverlay);

        void SetIgnoredWindows(const std::vector<HWND>& hWnds);
        void JoinWindows(HWND joinHwnd, HWND toHwnd);
        void JoinPreviousWindow();
        void PopFocusedWindow();

        /// @brief Pop the specified window from its current layer and create a new layer for it.
        void PopWindow(HWND hWnd);

        /// @brief Move hWnd to an existing layer.
        /// Deletes the old layer if it becomes empty.
        void SetLayer(HWND hWnd, LayerId newLayer);
        void UpdateZOrder();

        const WindowMonitor& GetWindowMonitor() const;

        /// @brief Get the window that was focused before `hWnd`.
        HWND GetPreviousWindow(HWND hWnd) const;

        std::optional<LayerId> GetLayerId(HWND hWnd) const;
        std::optional<LayerId> GetFocusedLayerId() const;
        std::vector<LayerId> GetLayerIdsInZOrder() const;
        std::vector<HWND> GetLayerWindowsInZOrder(LayerId id) const;
        std::unordered_map<LayerId, std::unordered_set<HWND>> GetLayers() const;

    private:
        void SetZOrder(HWND hWnd, HWND insertAfter) const;

        void WindowAddedCb(const WindowMonitor::WindowInfo& wi);
        void WindowRemovedCb(HWND hWnd);
        void WindowForegroundCb(const WindowMonitor::WindowInfo& wi);

        void UpdateWindowsZOrder();
        void UpdateLayerZOrder(HWND focused);

        std::vector<HWND> BuildLayerZOrder(HWND focused);

        LayerId NewLayer(HWND hWnd);
        void DeleteLayer(LayerId id);

        /// @brief Move hWnd to a newly created layer.
        /// Removes hWnd from its current layer and deletes the old layer if empty.
        /// @return The ID of the newly created layer.
        // LayerId PopToNewLayer(HWND hWnd);

        void MergeLayers(LayerId fromId, LayerId intoId);

        void DebugPrintInfoVector(const std::vector<WindowMonitor::WindowInfo>& wiv) const;
        void DebugPrintInfo(const WindowMonitor::WindowInfo& wi) const;
    private:
        std::mutex m_mutex;
        HWND m_hWndOverlay = nullptr;
        WindowMonitor m_wmon;
        ProcessBlacklist m_pbl;

        std::vector<HWND> m_ignoredWindows;
        std::vector<WindowMonitor::WindowInfo> m_zOrder;
        std::unordered_map<LayerId, std::unordered_set<HWND>> m_layers;
        std::unordered_map<HWND, LayerId> m_windowLayers;

        LayerId m_layerIdCounter = 0;
    };
}
