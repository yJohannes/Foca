#include "pch.h"
#include "WindowManager.h"

#include "Core/Log.h"
#include "Core/Assert.h"

#include "Types.h"
#include "WindowMonitor.h"


namespace Foca::Windowing
{
    WindowManager::WindowManager()
    {
    }

    void WindowManager::Initialize(HWND overlay_hwnd)
    {
        FOCA_LOG_DEBUG("Initializing WindowManager");
        overlay_hwnd_ = overlay_hwnd;

        FOCA_LOG_DEBUG("window_monitor_.Initalize()");
        window_monitor_.Initialize({
            .on_window_added = std::bind_front(&WindowManager::OnWindowAdded, this),
            .on_window_removed = std::bind_front(&WindowManager::OnWindowRemoved, this),
            .on_window_foreground = std::bind_front(&WindowManager::OnWindowForeground, this) });

        FOCA_LOG_DEBUG("window_monitor_.Start()");
        window_monitor_.Start();
        FOCA_LOG_DEBUG("Printing windows after window_monitor_.Start()");
        DebugPrintWindowInfos(window_monitor_.GetTrackedWindows());


        FOCA_LOG_DEBUG("Updating Z-order");
        RefreshWindowsInZOrder();
    }

    void WindowManager::AddIgnoredWindows(const std::vector<HWND>& hwnds)
    {
        for (const auto& hwnd : hwnds)
        {
            ignored_windows_.emplace_back(hwnd);
        }
    }

    void WindowManager::PlaceWindowAfter(HWND hwnd, HWND insert_after_hwnd) const
    {
        FOCA_ASSERT(hwnd != nullptr, "hwnd is nullptr.");
        FOCA_ASSERT(insert_after_hwnd != nullptr, "insert_after_hwnd is nullptr.");


        BOOL succeeded = ::SetWindowPos(
            hwnd,
            insert_after_hwnd,
            0, 0, 0, 0,
            SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);

        if (!succeeded)
        {
            FOCA_LOG_ERROR(
                "SetWindowPos failed for HWND={:#x}, error={}",
                reinterpret_cast<std::uintptr_t>(hwnd),
                ::GetLastError());
        }
    }

    void WindowManager::RefreshWindowsInZOrder()
    {
        windows_in_z_order_.clear();

        for (
            HWND hwnd = ::GetTopWindow(nullptr);
            hwnd != nullptr;
            hwnd = ::GetWindow(hwnd, GW_HWNDNEXT))
        {
            if (!window_monitor_.IsTrackedWindow(hwnd))
                continue;

            windows_in_z_order_.push_back(WindowMonitor::QueryWindowInfo(hwnd));
        }
    }

    std::vector<HWND> WindowManager::BuildFocusedLayerZOrder(HWND focused_hwnd)
    {
        std::vector<HWND> z_ordered_hwnds;

        RefreshWindowsInZOrder();

        const auto layer_it = window_to_layer_.find(focused_hwnd);

        if (layer_it == window_to_layer_.end())
            return z_ordered_hwnds;

        const LayerId layer_id = layer_it->second;
        const auto layer_windows_it = layer_windows_.find(layer_id);

        if (layer_windows_it == layer_windows_.end())
            return z_ordered_hwnds;

        const auto& layer_hwnds = layer_windows_it->second;

        for (const auto& window_info : windows_in_z_order_)
        {
            // Skip minimized windows
            if (layer_hwnds.contains(window_info.hwnd))
            // if (layer_hwnds.contains(window_info.hwnd) && !::IsIconic(window_info.hwnd))
                z_ordered_hwnds.push_back(window_info.hwnd);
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
        z_ordered_hwnds.push_back(overlay_hwnd_);

        return z_ordered_hwnds;
    }

    void WindowManager::ApplyLayerZOrder(HWND focused_hwnd)
    {
        if (focused_hwnd == nullptr)
        {
            FOCA_LOG_DEBUG("ApplyLayerZOrder: focused_hwnd is nullptr.");
            return;
        }
        // FOCA_ASSERT(focused_hwnd != nullptr, "focused_hwnd is nullptr");

        std::vector<HWND> z_ordered_hwnds;
        {
            std::lock_guard lock(mutex_);
            z_ordered_hwnds = BuildFocusedLayerZOrder(focused_hwnd);
        }

        /*
         * Top -> bottom.
         */
        for (size_t i = 1; i < z_ordered_hwnds.size(); ++i)
            PlaceWindowAfter(z_ordered_hwnds[i], z_ordered_hwnds[i - 1]);
    }

    void WindowManager::FocusWindow(HWND hwnd) const
    {
        ::SetForegroundWindow(hwnd);
    }


    LayerId WindowManager::CreateLayerForWindow(HWND hwnd)
    {
        FOCA_ASSERT(hwnd != nullptr, "hwnd is nullptr.");

        // Remove from the previous layer, if any.
        const auto window_layer_it = window_to_layer_.find(hwnd);

        if (window_layer_it != window_to_layer_.end())
        {
            const LayerId old_layer_id = window_layer_it->second;

            auto old_layer_it = layer_windows_.find(old_layer_id);
            FOCA_ASSERT(old_layer_it != layer_windows_.end(), "Invalid old layer.");

            old_layer_it->second.erase(hwnd);
            window_to_layer_.erase(window_layer_it);

            if (old_layer_it->second.empty())
                layer_windows_.erase(old_layer_it);
        }

        // Create the new layer.
        const LayerId new_layer_id = next_layer_id_++;

        layer_windows_.emplace(new_layer_id, std::unordered_set<HWND>{ hwnd });
        window_to_layer_[hwnd] = new_layer_id;

        return new_layer_id;
    }

    void WindowManager::DeleteEmptyLayer(LayerId layer_id)
    {
        const auto layer_it = layer_windows_.find(layer_id);

        FOCA_ASSERT(layer_it != layer_windows_.end(),
            "Trying to delete a layer that doesn't exist.");

        FOCA_ASSERT(layer_it->second.empty(),
            "Trying to delete a non-empty layer.");

        layer_windows_.erase(layer_id);
    }

    void WindowManager::MoveWindowToNewLayer(HWND hwnd)
    {
        if (!hwnd)
        {
            FOCA_ASSERT(false, "MoveWindowToNewLayer: Invalid HWND.");
            return;
        }

        if (!window_to_layer_.contains(hwnd))
        {
            FOCA_ASSERT(false, "MoveWindowToNewLayer: Window is not associated with any layer.");
            return;
        }

        const auto layer_id = GetWindowLayerId(hwnd);

        FOCA_ASSERT(layer_id, "MoveWindowToNewLayer: This should never happen, window is not associated with any layer.");

        if (layer_windows_.at(*layer_id).size() == 1)
            return; // No need to make a new layer

        // CreateLayerForWindow automatically detaches it from its old layer.
        CreateLayerForWindow(hwnd);
    }

    void WindowManager::MergePreviousLayerIntoFocusedLayer()
    {
        const HWND focused_hwnd = window_monitor_.GetFocusedWindow();
        const HWND previous_hwnd = GetPreviouslyFocusedWindow(focused_hwnd); // maybe wrong try h[0]

        if (previous_hwnd == nullptr)
        {
            FOCA_LOG_DEBUG("MergePreviousLayerIntoFocusedLayer: Previous window is nullptr.");
            return;
        }

        const auto focused_layer_id = GetWindowLayerId(focused_hwnd);

        if (!focused_layer_id)
        {
            FOCA_LOG_WARN(
                "MergePreviousLayerIntoFocusedLayer: Current window is not associated with any layer. HWND={:#x}",
                reinterpret_cast<std::uintptr_t>(focused_hwnd));
            FOCA_ASSERT(false, "MergePreviousLayerIntoFocusedLayer: Current window is not associated with any layer.");
            return;
        }

        const auto previous_layer_id = GetWindowLayerId(previous_hwnd);

        if (!previous_layer_id)
        {
            FOCA_LOG_WARN(
                "MergePreviousLayerIntoFocusedLayer: Previous window is not associated with any layer. HWND={:#x}",
                reinterpret_cast<std::uintptr_t>(previous_hwnd));
            FOCA_ASSERT(false, "MergePreviousLayerIntoFocusedLayer: Previous window is not associated with any layer.");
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
        MergeLayers(*previous_layer_id, *focused_layer_id);

        /*
         * Keep current focused and place the merged layer above
         * the overlay.
         */
        ApplyLayerZOrder(focused_hwnd);
    }

    void WindowManager::MoveFocusedWindowToNewLayer()
    {
        const auto focus_history = window_monitor_.GetFocusHistory();

        if (focus_history.empty())
            return;

        MoveWindowToNewLayer(focus_history[0]);
    }

    std::unordered_map<LayerId, std::unordered_set<HWND>>
        WindowManager::GetAllLayers() const
    {
        return layer_windows_;
    }

    bool WindowManager::LayerContainsWindow(LayerId layer_id, HWND hwnd) const
    {
        return layer_windows_.at(layer_id).contains(hwnd);
    }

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


    std::vector<LayerId> WindowManager::GetLayerIdsInZOrder() const
    {
        std::vector<LayerId> layer_ids;
        std::unordered_set<LayerId> seen_layer_ids;

        layer_ids.reserve(windows_in_z_order_.size());

        for (const WindowInfo& window_info : windows_in_z_order_)
        {
            const auto it = window_to_layer_.find(window_info.hwnd);

            if (it == window_to_layer_.end())
            {
                FOCA_LOG_ERROR("GetLayerIdsInZOrder: HWND not found in window_to_layer_: 0x{:X}",
                    reinterpret_cast<std::uintptr_t>(window_info.hwnd));

                FOCA_ASSERT(false, "GetLayerIdsInZOrder: HWND missing from window_to_layer_");
                continue;
            }

            const LayerId layer_id = it->second;

            if (seen_layer_ids.insert(layer_id).second)
                layer_ids.push_back(layer_id);
        }

        return layer_ids;
    }


    std::unordered_set<HWND> WindowManager::GetLayerWindows(LayerId layer_id) const
    {
        return layer_windows_.at(layer_id);
    }

    std::vector<HWND> WindowManager::GetLayerWindowsInZOrder(LayerId layer_id) const
    {
        std::vector<HWND> layer_hwnds;

        const auto layer_it = layer_windows_.find(layer_id);

        FOCA_ASSERT(
            layer_it != layer_windows_.end(),
            std::format(
                "GetLayerWindowsInZOrder: LayerId {} not found in layer_windows_.",
                layer_id)
        );

        layer_hwnds.reserve(layer_it->second.size());

        for (const WindowInfo& window_info : windows_in_z_order_)
        {
            const auto it = window_to_layer_.find(window_info.hwnd);

            if (it != window_to_layer_.end() &&
                it->second == layer_id)
            {
                layer_hwnds.push_back(window_info.hwnd);
            }
        }

        return layer_hwnds;
    }

    void WindowManager::MoveWindowToExistingLayer(HWND hwnd, LayerId target_layer_id)
    {
        FOCA_ASSERT(hwnd != nullptr, "hwnd is nullptr.");

        auto target_layer_it = layer_windows_.find(target_layer_id);
        FOCA_ASSERT(target_layer_it != layer_windows_.end(), "Invalid LayerId.");

        auto window_layer_it = window_to_layer_.find(hwnd);

        if (window_layer_it != window_to_layer_.end())
        {
            LayerId old_layer_id = window_layer_it->second;

            if (old_layer_id == target_layer_id)
                return;

            auto old_layer_it = layer_windows_.find(old_layer_id);
            FOCA_ASSERT(old_layer_it != layer_windows_.end(), "Window references invalid layer.");

            old_layer_it->second.erase(hwnd);

            if (old_layer_it->second.empty())
                layer_windows_.erase(old_layer_id);
        }

        target_layer_it->second.insert(hwnd);
        window_to_layer_[hwnd] = target_layer_id;
    }

    void WindowManager::ApplyFocusedLayerZOrder()
    {
        ApplyLayerZOrder(window_monitor_.GetFocusedWindow());
    }

    std::optional<LayerId> WindowManager::GetWindowLayerId(HWND hwnd) const
    {
        const auto layer_it = window_to_layer_.find(hwnd);

        if (layer_it == window_to_layer_.end())
        {
            FOCA_LOG_WARN(
                "GetWindowLayerId: Window is not associated with any layer. HWND={:#x}",
                reinterpret_cast<std::uintptr_t>(hwnd));
            FOCA_ASSERT(false, "GetWindowLayerId: Window is not associated with any layer.");
            return std::nullopt;
        }

        return layer_it->second;
    }

    std::optional<LayerId> WindowManager::GetFocusedLayerId() const
    {
        return GetWindowLayerId(window_monitor_.GetFocusedWindow());
    }

    void WindowManager::MergeLayers(LayerId source_layer_id, LayerId destination_layer_id)
    {
        FOCA_ASSERT(source_layer_id != destination_layer_id, "MergeLayers: Source layer is destination layer.");

        auto& destination_hwnds = layer_windows_.at(destination_layer_id);
        auto& source_hwnds = layer_windows_.at(source_layer_id);

        for (const HWND hwnd : source_hwnds)
        {
            destination_hwnds.insert(hwnd);
            window_to_layer_[hwnd] = destination_layer_id;
        }

        layer_windows_.erase(source_layer_id);
    }

    void WindowManager::OnWindowAdded(const WindowInfo& window_info)
    {
        FOCA_ASSERT(window_info.hwnd != overlay_hwnd_, "OnWindowAdded: Received the overlay HWND.");
        FOCA_ASSERT(!window_to_layer_.contains(window_info.hwnd), "OnWindowAdded: HWND is already in a layer.");

        CreateLayerForWindow(window_info.hwnd);

        // Dont do this because not all newly opened windows should be brought to foreground.
        // ApplyFocusedLayerZOrder();
    }

    void WindowManager::OnWindowRemoved(HWND hwnd)
    {
        const auto it = window_to_layer_.find(hwnd);

        if (it == window_to_layer_.end())
            return;

        const LayerId layer_id = it->second;

        window_to_layer_.erase(hwnd);
        layer_windows_[layer_id].erase(hwnd);

        if (layer_windows_[layer_id].empty())
            DeleteEmptyLayer(layer_id);
    }

    void WindowManager::OnWindowForeground(const WindowInfo& window_info)
    {
        if (window_info.hwnd == overlay_hwnd_)
            return;

        FOCA_LOG_DEBUG("OnWindowForeground: New window:");
        DebugPrintWindowInfo(window_info);

        FOCA_ASSERT(window_to_layer_.contains(window_info.hwnd), "OnWindowForeground: Foreground window not in a layer.");

        auto it = window_to_layer_.find(window_info.hwnd);

        LayerId layer_id;
        if (it == window_to_layer_.end())
        {
            layer_id = -1; // wraps around to the max value of LayerId
            FOCA_LOG_ERROR("WINDOW WITHOUT LAYER LEAKED INSIDE OnWindowForeground.");
        }
        else
            layer_id = it->second;

        FOCA_LOG_DEBUG(
            "Layer={} IsUserWindow={} tracked={}, root={:#x}, owner={:#x}",
            layer_id,
            reinterpret_cast<std::uintptr_t>(window_info.hwnd),
            window_monitor_.IsUserFacingWindow(window_info.hwnd),
            window_monitor_.IsTrackedWindow(window_info.hwnd),
            reinterpret_cast<std::uintptr_t>(::GetAncestor(window_info.hwnd, GA_ROOT)),
            reinterpret_cast<std::uintptr_t>(::GetWindow(window_info.hwnd, GW_OWNER)));

        FOCA_LOG_DEBUG("");

        ApplyLayerZOrder(window_info.hwnd);
    }

    void WindowManager::DebugPrintWindowInfos(const std::vector<WindowInfo>& window_infos) const
    {
        for (const auto& window_info : window_infos)
        {
            DebugPrintWindowInfo(window_info);
        }
    }

    void WindowManager::DebugPrintWindowInfo(const WindowInfo& window_info) const
    {
        const auto it = window_to_layer_.find(window_info.hwnd);

        if (it == window_to_layer_.end())
        {
            FOCA_LOG_DEBUG(
                "L: <none> WindowInfo: hwnd={}, title='{}', processId={}, className='{}', executablePath='{}'",
                static_cast<void*>(window_info.hwnd),
                std::string(window_info.title.begin(), window_info.title.end()),
                window_info.process_id,
                std::string(window_info.class_name.begin(), window_info.class_name.end()),
                std::string(window_info.executable_path.begin(), window_info.executable_path.end())
            );

            return;
        }

        FOCA_LOG_DEBUG(
            "L: {} WindowInfo: hwnd={}, title='{}', processId={}, className='{}', executablePath='{}'",
            static_cast<uint64_t>(it->second),
            static_cast<void*>(window_info.hwnd),
            std::string(window_info.title.begin(), window_info.title.end()),
            window_info.process_id,
            std::string(window_info.class_name.begin(), window_info.class_name.end()),
            std::string(window_info.executable_path.begin(), window_info.executable_path.end())
        );
    }
}

// #include "pch.h"
// #include "WindowManager.h"

// #include "WindowMonitor.h"
// #include "Core/Log.h"
// #include "Core/Assert.h"


// namespace Foca::Windowing
// {
//     WindowManager::WindowManager()
//     {
//     }

//     void WindowManager::Initialize(HWND hwndOverlay)
//     {
//         FOCA_LOG_DEBUG("Initializing WindowManager");
//         m_hwndOverlay = hwndOverlay;

//         FOCA_LOG_DEBUG("m_wmon.Initalize()");
//         m_wmon.Initialize({
//             .added = std::bind_front(&WindowManager::WindowAddedCb, this),
//             .removed = std::bind_front(&WindowManager::WindowRemovedCb, this),
//             .foreground = std::bind_front(&WindowManager::WindowForegroundCb, this) });

//         FOCA_LOG_DEBUG("m_wmon.Start()");
//         m_wmon.Start();
//         FOCA_LOG_DEBUG("Printing windows after m_wmon.Start()");
//         DebugPrintInfoVector(m_wmon.GetWindows());


//         FOCA_LOG_DEBUG("Updating Z-order");
//         UpdateWindowsZOrder();
//     }

//     void WindowManager::SetIgnoredWindows(const std::vector<HWND>& hwnds)
//     {
//         for (const auto& h : hwnds)
//         {
//             m_ignoredWindows.emplace_back(h);
//         }
//     }

//     void WindowManager::SetZOrder(HWND hwnd, HWND insertAfter) const
//     {
//         FOCA_ASSERT(hwnd != nullptr, "hwnd is nullptr.");
//         FOCA_ASSERT(insertAfter != nullptr, "insertAfter is nullptr.");


//         BOOL result = ::SetWindowPos(
//             hwnd,
//             insertAfter,
//             0, 0, 0, 0,
//             SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);

//         if (!result)
//         {
//             FOCA_LOG_ERROR(
//                 "SetWindowPos failed for HWND={:#x}, error={}",
//                 reinterpret_cast<std::uintptr_t>(hwnd),
//                 ::GetLastError());
//         }
//     }

//     void WindowManager::UpdateWindowsZOrder()
//     {
//         m_zOrder.clear();

//         for (
//             HWND hwnd = ::GetTopWindow(nullptr);
//             hwnd != nullptr;
//             hwnd = ::GetWindow(hwnd, GW_HWNDNEXT))
//         {
//             if (!m_wmon.IsTrackedWindow(hwnd))
//                 continue;

//             m_zOrder.push_back(WindowMonitor::GetWindowInfo(hwnd));
//         }
//     }

//     std::vector<HWND> WindowManager::BuildLayerZOrder(HWND focused)
//     {
//         std::vector<HWND> zOrdered;

//         UpdateWindowsZOrder();

//         const auto layerIt = m_windowLayers.find(focused);

//         if (layerIt == m_windowLayers.end())
//             return zOrdered;

//         const LayerId layerId = layerIt->second;
//         const auto layerWindowsIt = m_layers.find(layerId);

//         if (layerWindowsIt == m_layers.end())
//             return zOrdered;

//         const auto& windows = layerWindowsIt->second;

//         for (const auto& wi : m_zOrder)
//         {
//             // Skip minimized windows
//             if (windows.contains(wi.hwnd))
//             // if (windows.contains(wi.hwnd) && !::IsIconic(wi.hwnd))
//                 zOrdered.push_back(wi.hwnd);
//         }

//         if (zOrdered.empty())
//             return zOrdered;

//         /*
//         * Ensure the focused window is the top of its layer.
//         */
//         std::erase(zOrdered, focused);
//         zOrdered.insert(zOrdered.begin(), focused);

//         /*
//         * Overlay goes immediately below the entire layer.
//         */
//         zOrdered.push_back(m_hwndOverlay);

//         return zOrdered;
//     }

//     void WindowManager::UpdateLayerZOrder(HWND focused)
//     {
//         if (focused == nullptr)
//         {
//             FOCA_LOG_DEBUG("UpdateLayerZOrder: focused is nullptr.");
//             return;
//         }
//         // FOCA_ASSERT(focused != nullptr, "focused is nullptr");

//         std::vector<HWND> zOrdered;
//         {
//             std::lock_guard lock(m_mutex);
//             zOrdered = BuildLayerZOrder(focused);
//         }

//         /*
//          * Top -> bottom.
//          */
//         for (size_t i = 1; i < zOrdered.size(); ++i)
//             SetZOrder(zOrdered[i], zOrdered[i - 1]);
//     }

//     // LayerId WindowManager::NewLayer(HWND hwnd)
//     // {
//     //     FOCA_ASSERT(hwnd != nullptr, "hwnd is nullptr.");

//     //     LayerId id = m_layerIdCounter++;

//     //     m_layers.emplace(id, std::unordered_set<HWND>{ hwnd });
//     //     m_windowLayers[hwnd] = id;

//     //     return id;
//     // }

//     LayerId WindowManager::NewLayer(HWND hwnd)
//     {
//         FOCA_ASSERT(hwnd != nullptr, "hwnd is nullptr.");

//         // Remove from the previous layer, if any.
//         const auto it = m_windowLayers.find(hwnd);

//         if (it != m_windowLayers.end())
//         {
//             const LayerId oldLayer = it->second;

//             auto oldLayerIt = m_layers.find(oldLayer);
//             FOCA_ASSERT(oldLayerIt != m_layers.end(), "Invalid old layer.");

//             oldLayerIt->second.erase(hwnd);
//             m_windowLayers.erase(it);

//             if (oldLayerIt->second.empty())
//                 m_layers.erase(oldLayerIt);
//         }

//         // Create the new layer.
//         const LayerId id = m_layerIdCounter++;

//         m_layers.emplace(id, std::unordered_set<HWND>{ hwnd });
//         m_windowLayers[hwnd] = id;

//         return id;
//     }

//     void WindowManager::DeleteLayer(LayerId id)
//     {
//         const auto it = m_layers.find(id);

//         FOCA_ASSERT(it != m_layers.end(),
//             "Trying to delete a layer that doesn't exist.");

//         FOCA_ASSERT(it->second.empty(),
//             "Trying to delete a non-empty layer.");

//         m_layers.erase(id);
//     }


//     //void WindowManager::JoinWindows(HWND joinHwnd, HWND toHwnd)
//     //{
//     //    if (!joinHwnd || !toHwnd)
//     //    {
//     //        FOCA_LOG_WARN(
//     //            "JoinWindow: Invalid HWNDs provided. joinHwnd={:#x}, toHwnd={:#x}",
//     //            reinterpret_cast<std::uintptr_t>(joinHwnd),
//     //            reinterpret_cast<std::uintptr_t>(toHwnd));
//     //        FOCA_ASSERT(false, "JoinWindow: Invalid HWNDs provided.");
//     //        return;
//     //    }

//     //    auto w = m_wmon.GetWindowsMap();


//     //    if (!w.contains(joinHwnd))
//     //    {
//     //        FOCA_LOG_WARN(
//     //            "JoinWindow: Window to join is not tracked by WindowMonitor. HWND={:#x}",
//     //            reinterpret_cast<std::uintptr_t>(joinHwnd));
//     //        FOCA_ASSERT(false, "JoinWindow: Window to join is not tracked by WindowMonitor.");
//     //        return;
//     //    }

//     //    const auto joinLayerIt = m_windowLayers.find(joinHwnd);
//     //    if (joinLayerIt == m_windowLayers.end())
//     //        return;

//     //    if (!w.contains(toHwnd))
//     //        return;

//     //    const auto toLayerIt = m_windowLayers.find(toHwnd);
//     //    if (toLayerIt == m_windowLayers.end())
//     //        return;

//     //    const LayerId toLayer = toLayerIt->second;
//     //    const LayerId joinLayer = joinLayerIt->second;

//     //    if (joinLayer == toLayer)
//     //        return;

//     //    SetLayer(joinHwnd, toLayer);

//     //    /*
//     //     * Keep the focused window focused.
//     //     */
//     //    UpdateLayerZOrder(m_wmon.GetFocusedWindow());
//     //}


//     void WindowManager::PopWindow(HWND hwnd)
//     {
//         if (!hwnd)
//         {
//             FOCA_ASSERT(false, "PopWindow: Invalid HWND.");
//             return;
//         }

//         if (!m_windowLayers.contains(hwnd))
//         {
//             FOCA_ASSERT(false, "PopWindow: Window is not associated with any layer.");
//             return;
//         }

//         const auto id = GetLayerId(hwnd);

//         FOCA_ASSERT(id, "PopWindow: This should never happen, window is not associated with any layer.");

//         if (m_layers.at(*id).size() == 1)
//             return; // No need to make a new layer

//         // NewLayer automatically detaches it from its old layer.
//         NewLayer(hwnd);
//     }



//     void WindowManager::JoinPreviousWindow()
//     {
//         const HWND curr = m_wmon.GetFocusedWindow();
//         const HWND prev = GetPreviousWindow(curr); // maybe wrong try h[0]

//         if (prev == nullptr)
//         {
//             FOCA_LOG_DEBUG("JoinPreviousWindow: Previous window is nullptr.");
//             return;
//         }

//         const auto currentLayer = GetLayerId(curr);

//         if (!currentLayer)
//         {
//             FOCA_LOG_WARN(
//                 "JoinPreviousWindow: Current window is not associated with any layer. HWND={:#x}",
//                 reinterpret_cast<std::uintptr_t>(curr));
//             FOCA_ASSERT(false, "JoinPreviousWindow: Current window is not associated with any layer.");
//             return;
//         }

//         const auto previousLayer = GetLayerId(prev);

//         if (!previousLayer)
//         {
//             FOCA_LOG_WARN(
//                 "JoinPreviousWindow: Previous window is not associated with any layer. HWND={:#x}",
//                 reinterpret_cast<std::uintptr_t>(prev));
//             FOCA_ASSERT(false, "JoinPreviousWindow: Previous window is not associated with any layer.");
//             return;
//         }

//         if (currentLayer == previousLayer)
//         {
//             FOCA_LOG_DEBUG("JoinPreviousWindow: Current layer = previous layer");
//             return;
//         }

//         /*
//          * Different layers:
//          *
//          * Merge the entire previous layer into the current layer.
//          */
//         MergeLayers(*previousLayer, *currentLayer);

//         /*
//          * Keep current focused and place the merged layer above
//          * the overlay.
//          */
//         UpdateLayerZOrder(curr);
//     }

//     void WindowManager::PopFocusedWindow()
//     {
//         const auto history = m_wmon.GetFocusHistory();

//         if (history.empty())
//             return;

//         PopWindow(history[0]);
//     }

//     // void WindowManager::PopFocusedWindow()
//     // {
//     //     const auto h = m_wmon.GetFocusHistory();

//     //     if (h.empty())
//     //         return;

//     //     const HWND current = h[0];

//     //     const auto currentLayerIt = m_windowLayers.find(current);

//     //     if (currentLayerIt == m_windowLayers.end())
//     //         return;

//     //     NewLayer(current);

//     //     UpdateLayerZOrder(current);
//     // }

//     std::unordered_map<LayerId, std::unordered_set<HWND>>
//         WindowManager::GetLayers() const
//     {
//         return m_layers;
//     }

//     const WindowMonitor& WindowManager::GetWindowMonitor() const
//     {
//         return m_wmon;
//     }

//     HWND WindowManager::GetPreviousWindow(HWND hwnd) const
//     {
//         const auto h = m_wmon.GetFocusHistory();

//         const auto it = std::find(h.begin(), h.end(), hwnd);

//         if (it == h.end() || std::next(it) == h.end())
//             return nullptr;

//         return *std::next(it);
//     }

//     std::vector<LayerId> WindowManager::GetLayerIdsInZOrder() const
//     {
//         std::vector<LayerId> result;
//         std::unordered_set<LayerId> seen;

//         result.reserve(m_zOrder.size());

//         for (const WindowMonitor::WindowInfo& wi : m_zOrder)
//         {
//             const auto it = m_windowLayers.find(wi.hwnd);

//             if (it == m_windowLayers.end())
//             {
//                 FOCA_LOG_ERROR("GetLayerIdsInZOrder: HWND not found in m_windowLayers: 0x{:X}",
//                     reinterpret_cast<std::uintptr_t>(wi.hwnd));

//                 FOCA_ASSERT(false, "GetLayerIdsInZOrder: HWND missing from m_windowLayers");
//                 continue;
//             }

//             const LayerId layerId = it->second;

//             if (seen.insert(layerId).second)
//                 result.push_back(layerId);
//         }

//         return result;
//     }

//     std::vector<HWND> WindowManager::GetLayerWindowsInZOrder(LayerId id) const
//     {
//         std::vector<HWND> result;

//         const auto layerIt = m_layers.find(id);

//         FOCA_ASSERT(
//             layerIt != m_layers.end(),
//             std::format(
//                 "GetLayerWindowsInZOrder: LayerId {} not found in m_layers.",
//                 id)
//         );

//         result.reserve(layerIt->second.size());

//         for (const WindowMonitor::WindowInfo& wi : m_zOrder)
//         {
//             const auto it = m_windowLayers.find(wi.hwnd);

//             if (it != m_windowLayers.end() &&
//                 it->second == id)
//             {
//                 result.push_back(wi.hwnd);
//             }
//         }

//         return result;
//     }

//     void WindowManager::SetLayer(HWND hwnd, LayerId newLayer)
//     {
//         FOCA_ASSERT(hwnd != nullptr, "hwnd is nullptr.");

//         auto newLayerIt = m_layers.find(newLayer);
//         FOCA_ASSERT(newLayerIt != m_layers.end(), "Invalid LayerId.");

//         auto winIt = m_windowLayers.find(hwnd);

//         if (winIt != m_windowLayers.end())
//         {
//             LayerId oldLayer = winIt->second;

//             if (oldLayer == newLayer)
//                 return;

//             auto oldLayerIt = m_layers.find(oldLayer);
//             FOCA_ASSERT(oldLayerIt != m_layers.end(), "Window references invalid layer.");


//             //assert(oldLayer != newLayer && "Cannot merge a layer with itself.");

//             oldLayerIt->second.erase(hwnd);

//             if (oldLayerIt->second.empty())
//                 m_layers.erase(oldLayer);
//         }

//         newLayerIt->second.insert(hwnd);
//         m_windowLayers[hwnd] = newLayer;
//     }

//     void WindowManager::UpdateZOrder()
//     {
//         UpdateLayerZOrder(m_wmon.GetFocusedWindow());
//     }


//     std::optional<LayerId> WindowManager::GetLayerId(HWND hwnd) const
//     {
//         const auto currLayerIt = m_windowLayers.find(hwnd);

//         if (currLayerIt == m_windowLayers.end())
//         {
//             FOCA_LOG_WARN(
//                 "GetLayer: Window is not associated with any layer. HWND={:#x}",
//                 reinterpret_cast<std::uintptr_t>(hwnd));
//             FOCA_ASSERT(false, "GetLayer: Window is not associated with any layer.");
//             return std::nullopt;
//         }

//         return currLayerIt->second;
//     }

//     std::optional<LayerId> WindowManager::GetFocusedLayerId() const
//     {
//         return GetLayerId(m_wmon.GetFocusedWindow());
//     }


//     void WindowManager::MergeLayers(LayerId fromId, LayerId intoId)
//     {
//         assert(fromId != intoId);

//         auto& destination = m_layers.at(intoId);
//         auto& source = m_layers.at(fromId);

//         for (const HWND hwnd : source)
//         {
//             destination.insert(hwnd);
//             m_windowLayers[hwnd] = intoId;
//         }

//         m_layers.erase(fromId);
//     }

//     void WindowManager::WindowAddedCb(const WindowMonitor::WindowInfo& wi)
//     {
//         FOCA_ASSERT(wi.hwnd != m_hwndOverlay, "WindowAddedCb: Received the overlay HWND.");
//         FOCA_ASSERT(!m_windowLayers.contains(wi.hwnd), "WindowAddedCb: HWND is already in a layer.");

//         NewLayer(wi.hwnd);

//         // Dont do this because not all newly opened windows should be brought to foreground.
//         // UpdateZOrder();
//     }

//     void WindowManager::WindowRemovedCb(HWND hwnd)
//     {
//         const auto it = m_windowLayers.find(hwnd);

//         if (it == m_windowLayers.end())
//             return;

//         const LayerId layerId = it->second;

//         m_windowLayers.erase(hwnd);
//         m_layers[layerId].erase(hwnd);

//         if (m_layers[layerId].empty())
//             DeleteLayer(layerId);
//     }

//     void WindowManager::WindowForegroundCb(const WindowMonitor::WindowInfo& wi)
//     {
//         if (wi.hwnd == m_hwndOverlay)
//             return;

//         FOCA_LOG_DEBUG("WindowForegroundCb: New window:");
//         DebugPrintInfo(wi);

//         FOCA_ASSERT(m_windowLayers.contains(wi.hwnd), "WindowForegroundCb: Foreground window not in a layer.");

//         auto it = m_windowLayers.find(wi.hwnd);

//         LayerId layer;
//         if (it == m_windowLayers.end())
//         {
//             layer = -1; // overflow to max since fuckass stl limits don't wanna work
//             FOCA_LOG_ERROR("WINDOW WITHOUT LAYER LEAKED INSIDE WindowForegroundCb.");
//         }
//         else
//             layer = it->second;

//         FOCA_LOG_DEBUG(
//             "Layer={} IsUserWindow={} tracked={}, root={:#x}, owner={:#x}",
//             layer,
//             reinterpret_cast<std::uintptr_t>(wi.hwnd),
//             m_wmon.IsUserWindow(wi.hwnd),
//             m_wmon.IsTrackedWindow(wi.hwnd),
//             reinterpret_cast<std::uintptr_t>(::GetAncestor(wi.hwnd, GA_ROOT)),
//             reinterpret_cast<std::uintptr_t>(::GetWindow(wi.hwnd, GW_OWNER)));

//         FOCA_LOG_DEBUG("");

//         UpdateLayerZOrder(wi.hwnd);
//     }

//     void WindowManager::DebugPrintInfoVector(const std::vector<WindowMonitor::WindowInfo>& wiv) const
//     {
//         for (const auto& wi : wiv)
//         {
//             DebugPrintInfo(wi);
//         }
//     }

//     void WindowManager::DebugPrintInfo(const WindowMonitor::WindowInfo& wi) const
//     {
//         const auto it = m_windowLayers.find(wi.hwnd);

//         if (it == m_windowLayers.end())
//         {
//             FOCA_LOG_DEBUG(
//                 "L: <none> WindowInfo: hwnd={}, title='{}', processId={}, className='{}', executablePath='{}'",
//                 static_cast<void*>(wi.hwnd),
//                 std::string(wi.title.begin(), wi.title.end()),
//                 wi.processId,
//                 std::string(wi.className.begin(), wi.className.end()),
//                 std::string(wi.executablePath.begin(), wi.executablePath.end())
//             );

//             return;
//         }

//         FOCA_LOG_DEBUG(
//             "L: {} WindowInfo: hwnd={}, title='{}', processId={}, className='{}', executablePath='{}'",
//             static_cast<uint64_t>(it->second),
//             static_cast<void*>(wi.hwnd),
//             std::string(wi.title.begin(), wi.title.end()),
//             wi.processId,
//             std::string(wi.className.begin(), wi.className.end()),
//             std::string(wi.executablePath.begin(), wi.executablePath.end())
//         );
//     }
// }
