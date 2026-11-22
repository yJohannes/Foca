#include "pch.h"
#include "WindowManager.h"

#include "WindowMonitor.h"
#include "Core/Log.h"
#include "Core/Assert.h"


namespace Foca::Windowing
{
    WindowManager::WindowManager()
    {
    }

    void WindowManager::Initialize(HWND hWndOverlay)
    {
        FOCA_LOG_DEBUG("Initializing WindowManager");
        m_hWndOverlay = hWndOverlay;

        FOCA_LOG_DEBUG("m_wmon.Initalize()");
        m_wmon.Initialize({
            .added = std::bind_front(&WindowManager::WindowAddedCb, this),
            .removed = std::bind_front(&WindowManager::WindowRemovedCb, this),
            .foreground = std::bind_front(&WindowManager::WindowForegroundCb, this) });

        FOCA_LOG_DEBUG("m_wmon.Start()");
        m_wmon.Start();
        FOCA_LOG_DEBUG("Printing windows after m_wmon.Start()");
        DebugPrintInfoVector(m_wmon.GetWindows());


        FOCA_LOG_DEBUG("Updating Z-order");
        UpdateWindowsZOrder();
    }

    void WindowManager::SetIgnoredWindows(const std::vector<HWND>& hWnds)
    {
        for (const auto& h : hWnds)
        {
            m_ignoredWindows.emplace_back(h);
        }
    }

    void WindowManager::SetZOrder(HWND hWnd, HWND insertAfter) const
    {
        FOCA_ASSERT(hWnd != nullptr, "hWnd is nullptr.");
        FOCA_ASSERT(insertAfter != nullptr, "insertAfter is nullptr.");


        BOOL result = ::SetWindowPos(
            hWnd,
            insertAfter,
            0, 0, 0, 0,
            SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);

        if (!result)
        {
            FOCA_LOG_ERROR(
                "SetWindowPos failed for HWND={:#x}, error={}",
                reinterpret_cast<std::uintptr_t>(hWnd),
                ::GetLastError());
        }
    }

    void WindowManager::UpdateWindowsZOrder()
    {
        m_zOrder.clear();

        for (
            HWND hWnd = ::GetTopWindow(nullptr);
            hWnd != nullptr;
            hWnd = ::GetWindow(hWnd, GW_HWNDNEXT))
        {
            if (!m_wmon.IsTrackedWindow(hWnd))
                continue;

            m_zOrder.push_back(WindowMonitor::GetWindowInfo(hWnd));
        }
    }

    std::vector<HWND> WindowManager::BuildLayerZOrder(HWND focused)
    {
        std::vector<HWND> zOrdered;

        UpdateWindowsZOrder();

        const auto layerIt = m_windowLayers.find(focused);

        if (layerIt == m_windowLayers.end())
            return zOrdered;

        const LayerId layerId = layerIt->second;
        const auto layerWindowsIt = m_layers.find(layerId);

        if (layerWindowsIt == m_layers.end())
            return zOrdered;

        const auto& windows = layerWindowsIt->second;

        for (const auto& wi : m_zOrder)
        {
            // Skip minimized windows
            if (windows.contains(wi.hWnd))
            // if (windows.contains(wi.hWnd) && !::IsIconic(wi.hWnd))
                zOrdered.push_back(wi.hWnd);
        }

        if (zOrdered.empty())
            return zOrdered;

        /*
        * Ensure the focused window is the top of its layer.
        */
        std::erase(zOrdered, focused);
        zOrdered.insert(zOrdered.begin(), focused);

        /*
        * Overlay goes immediately below the entire layer.
        */
        zOrdered.push_back(m_hWndOverlay);

        return zOrdered;
    }

    void WindowManager::UpdateLayerZOrder(HWND focused)
    {
        FOCA_ASSERT(focused != nullptr, "focused is nullptr");

        std::vector<HWND> zOrdered;
        {
            std::lock_guard lock(m_mutex);
            zOrdered = BuildLayerZOrder(focused);
        }

        /*
         * Top -> bottom.
         */
        for (size_t i = 1; i < zOrdered.size(); ++i)
            SetZOrder(zOrdered[i], zOrdered[i - 1]);
    }

    // LayerId WindowManager::NewLayer(HWND hWnd)
    // {
    //     FOCA_ASSERT(hWnd != nullptr, "hWnd is nullptr.");

    //     LayerId id = m_layerIdCounter++;

    //     m_layers.emplace(id, std::unordered_set<HWND>{ hWnd });
    //     m_windowLayers[hWnd] = id;

    //     return id;
    // }

    LayerId WindowManager::NewLayer(HWND hWnd)
    {
        FOCA_ASSERT(hWnd != nullptr, "hWnd is nullptr.");

        // Remove from the previous layer, if any.
        const auto it = m_windowLayers.find(hWnd);

        if (it != m_windowLayers.end())
        {
            const LayerId oldLayer = it->second;

            auto oldLayerIt = m_layers.find(oldLayer);
            FOCA_ASSERT(oldLayerIt != m_layers.end(), "Invalid old layer.");

            oldLayerIt->second.erase(hWnd);
            m_windowLayers.erase(it);

            if (oldLayerIt->second.empty())
                m_layers.erase(oldLayerIt);
        }

        // Create the new layer.
        const LayerId id = m_layerIdCounter++;

        m_layers.emplace(id, std::unordered_set<HWND>{ hWnd });
        m_windowLayers[hWnd] = id;

        return id;
    }

    void WindowManager::DeleteLayer(LayerId id)
    {
        const auto it = m_layers.find(id);

        FOCA_ASSERT(it != m_layers.end(),
            "Trying to delete a layer that doesn't exist.");

        FOCA_ASSERT(it->second.empty(),
            "Trying to delete a non-empty layer.");

        m_layers.erase(id);
    }


    //void WindowManager::JoinWindows(HWND joinHwnd, HWND toHwnd)
    //{
    //    if (!joinHwnd || !toHwnd)
    //    {
    //        FOCA_LOG_WARN(
    //            "JoinWindow: Invalid HWNDs provided. joinHwnd={:#x}, toHwnd={:#x}",
    //            reinterpret_cast<std::uintptr_t>(joinHwnd),
    //            reinterpret_cast<std::uintptr_t>(toHwnd));
    //        FOCA_ASSERT(false, "JoinWindow: Invalid HWNDs provided.");
    //        return;
    //    }

    //    auto w = m_wmon.GetWindowsMap();


    //    if (!w.contains(joinHwnd))
    //    {
    //        FOCA_LOG_WARN(
    //            "JoinWindow: Window to join is not tracked by WindowMonitor. HWND={:#x}",
    //            reinterpret_cast<std::uintptr_t>(joinHwnd));
    //        FOCA_ASSERT(false, "JoinWindow: Window to join is not tracked by WindowMonitor.");
    //        return;
    //    }

    //    const auto joinLayerIt = m_windowLayers.find(joinHwnd);
    //    if (joinLayerIt == m_windowLayers.end())
    //        return;

    //    if (!w.contains(toHwnd))
    //        return;

    //    const auto toLayerIt = m_windowLayers.find(toHwnd);
    //    if (toLayerIt == m_windowLayers.end())
    //        return;

    //    const LayerId toLayer = toLayerIt->second;
    //    const LayerId joinLayer = joinLayerIt->second;

    //    if (joinLayer == toLayer)
    //        return;

    //    SetLayer(joinHwnd, toLayer);

    //    /*
    //     * Keep the focused window focused.
    //     */
    //    UpdateLayerZOrder(m_wmon.GetFocusedWindow());
    //}


    void WindowManager::PopWindow(HWND hWnd)
    {
        if (!hWnd)
        {
            FOCA_ASSERT(false, "PopWindow: Invalid HWND.");
            return;
        }

        if (!m_windowLayers.contains(hWnd))
        {
            FOCA_ASSERT(false, "PopWindow: Window is not associated with any layer.");
            return;
        }

        // NewLayer automatically detaches it from its old layer.
        NewLayer(hWnd);

        UpdateLayerZOrder(hWnd); // Maybe move out of this function to allow for more control over Z-order updates.
    }



    void WindowManager::JoinPreviousWindow()
    {
        const HWND curr = m_wmon.GetFocusedWindow();
        const HWND prev = GetPreviousWindow(curr); // maybe wrong try h[0]

        if (prev == nullptr)
        {
            FOCA_LOG_DEBUG("JoinPreviousWindow: Previous window is nullptr.");
            return;
        }

        const auto currentLayer = GetLayerId(curr);

        if (!currentLayer)
        {
            FOCA_LOG_WARN(
                "JoinPreviousWindow: Current window is not associated with any layer. HWND={:#x}",
                reinterpret_cast<std::uintptr_t>(curr));
            FOCA_ASSERT(false, "JoinPreviousWindow: Current window is not associated with any layer.");
            return;
        }

        const auto previousLayer = GetLayerId(prev);

        if (!previousLayer)
        {
            FOCA_LOG_WARN(
                "JoinPreviousWindow: Previous window is not associated with any layer. HWND={:#x}",
                reinterpret_cast<std::uintptr_t>(prev));
            FOCA_ASSERT(false, "JoinPreviousWindow: Previous window is not associated with any layer.");
            return;
        }

        if (currentLayer == previousLayer)
        {
            FOCA_LOG_DEBUG("JoinPreviousWindow: Current layer = previous layer");
            return;
        }

        /*
         * Different layers:
         *
         * Merge the entire previous layer into the current layer.
         */
        MergeLayers(*previousLayer, *currentLayer);

        /*
         * Keep current focused and place the merged layer above
         * the overlay.
         */
        UpdateLayerZOrder(curr);
    }

    void WindowManager::PopFocusedWindow()
    {
        const auto history = m_wmon.GetFocusHistory();

        if (history.empty())
            return;

        PopWindow(history[0]);
    }

    // void WindowManager::PopFocusedWindow()
    // {
    //     const auto h = m_wmon.GetFocusHistory();

    //     if (h.empty())
    //         return;

    //     const HWND current = h[0];

    //     const auto currentLayerIt = m_windowLayers.find(current);

    //     if (currentLayerIt == m_windowLayers.end())
    //         return;

    //     NewLayer(current);

    //     UpdateLayerZOrder(current);
    // }

    std::unordered_map<LayerId, std::unordered_set<HWND>>
        WindowManager::GetLayers() const
    {
        return m_layers;
    }

    const WindowMonitor& WindowManager::GetWindowMonitor() const
    {
        return m_wmon;
    }

    HWND WindowManager::GetPreviousWindow(HWND hWnd) const
    {
        const auto h = m_wmon.GetFocusHistory();

        const auto it = std::find(h.begin(), h.end(), hWnd);

        if (it == h.end() || std::next(it) == h.end())
            return nullptr;

        return *std::next(it);
    }

    std::vector<LayerId> WindowManager::GetLayerIdsInZOrder() const
    {
        std::vector<LayerId> result;
        std::unordered_set<LayerId> seen;

        result.reserve(m_zOrder.size());

        for (const WindowMonitor::WindowInfo& wi : m_zOrder)
        {
            const auto it = m_windowLayers.find(wi.hWnd);

            if (it == m_windowLayers.end())
            {
                FOCA_LOG_ERROR("GetLayerIdsInZOrder: HWND not found in m_windowLayers: 0x{:X}",
                    reinterpret_cast<std::uintptr_t>(wi.hWnd));

                FOCA_ASSERT(false, "GetLayerIdsInZOrder: HWND missing from m_windowLayers");
                continue;
            }

            const LayerId layerId = it->second;

            if (seen.insert(layerId).second)
                result.push_back(layerId);
        }

        return result;
    }

    std::vector<HWND> WindowManager::GetLayerWindowsInZOrder(LayerId id) const
    {
        std::vector<HWND> result;

        const auto layerIt = m_layers.find(id);

        FOCA_ASSERT(
            layerIt != m_layers.end(),
            std::format(
                "GetLayerWindowsInZOrder: LayerId {} not found in m_layers.",
                id)
        );

        result.reserve(layerIt->second.size());

        for (const WindowMonitor::WindowInfo& wi : m_zOrder)
        {
            const auto it = m_windowLayers.find(wi.hWnd);

            if (it != m_windowLayers.end() &&
                it->second == id)
            {
                result.push_back(wi.hWnd);
            }
        }

        return result;
    }

    void WindowManager::SetLayer(HWND hWnd, LayerId newLayer)
    {
        FOCA_ASSERT(hWnd != nullptr, "hWnd is nullptr.");

        auto newLayerIt = m_layers.find(newLayer);
        FOCA_ASSERT(newLayerIt != m_layers.end(), "Invalid LayerId.");

        auto winIt = m_windowLayers.find(hWnd);

        if (winIt != m_windowLayers.end())
        {
            LayerId oldLayer = winIt->second;

            if (oldLayer == newLayer)
                return;

            auto oldLayerIt = m_layers.find(oldLayer);
            FOCA_ASSERT(oldLayerIt != m_layers.end(), "Window references invalid layer.");


            //assert(oldLayer != newLayer && "Cannot merge a layer with itself.");

            oldLayerIt->second.erase(hWnd);

            if (oldLayerIt->second.empty())
                m_layers.erase(oldLayer);
        }

        newLayerIt->second.insert(hWnd);
        m_windowLayers[hWnd] = newLayer;
    }

    void WindowManager::UpdateZOrder()
    {
        UpdateLayerZOrder(m_wmon.GetFocusedWindow());
    }


    std::optional<LayerId> WindowManager::GetLayerId(HWND hWnd) const
    {
        const auto currLayerIt = m_windowLayers.find(hWnd);

        if (currLayerIt == m_windowLayers.end())
        {
            FOCA_LOG_WARN(
                "GetLayer: Window is not associated with any layer. HWND={:#x}",
                reinterpret_cast<std::uintptr_t>(hWnd));
            FOCA_ASSERT(false, "GetLayer: Window is not associated with any layer.");
            return std::nullopt;
        }

        return currLayerIt->second;
    }

    std::optional<LayerId> WindowManager::GetFocusedLayerId() const
    {
        return GetLayerId(m_wmon.GetFocusedWindow());
    }


    void WindowManager::MergeLayers(LayerId fromId, LayerId intoId)
    {
        assert(fromId != intoId);

        auto& destination = m_layers.at(intoId);
        auto& source = m_layers.at(fromId);

        for (const HWND hWnd : source)
        {
            destination.insert(hWnd);
            m_windowLayers[hWnd] = intoId;
        }

        m_layers.erase(fromId);
    }

    void WindowManager::WindowAddedCb(const WindowMonitor::WindowInfo& wi)
    {
        // UpdateWindowsZOrder();

        //DebugPrintInfoVector(m_wmon.GetWindows());

        // FOCA_LOG_DEBUG("WindowAddedCb Before new layer:");

        // for (const auto& [layerId, hWnds] : m_layers)
        // {
        //     FOCA_LOG_DEBUG("Windows in layerId={}:", layerId);

        //     for (auto it = hWnds.begin(); it != hWnds.end(); ++it)
        //     {
        //         auto wi = m_wmon.GetWindowInfo(*it);

        //         FOCA_LOG_DEBUG(
        //             "hWnd='{:#x}', title='{}'",
        //             reinterpret_cast<std::uintptr_t>(wi.hWnd),
        //             std::string(wi.title.begin(), wi.title.end()));
        //     }
        // }

        FOCA_ASSERT(wi.hWnd != m_hWndOverlay, "WindowAddedCb: Received the overlay HWND.");
        FOCA_ASSERT(!m_windowLayers.contains(wi.hWnd), "WindowAddedCb: HWND is already in a layer.");

        NewLayer(wi.hWnd);

        // FOCA_LOG_DEBUG("WindowAddedCb after new layer:");

        // for (const auto& [layerId, hWnds] : m_layers)
        // {
        //     FOCA_LOG_DEBUG("Windows in layerId={}:", layerId);

        //     for (auto it = hWnds.begin(); it != hWnds.end(); ++it)
        //     {
        //         auto wi = m_wmon.GetWindowInfo(*it);

        //         FOCA_LOG_DEBUG(
        //             "hWnd='{:#x}', title='{}'",
        //             reinterpret_cast<std::uintptr_t>(wi.hWnd),
        //             std::string(wi.title.begin(), wi.title.end()));
        //     }
        // }

        UpdateLayerZOrder(wi.hWnd); // TODO: use wmon focused not this.
    }

    void WindowManager::WindowRemovedCb(HWND hWnd)
    {
        UpdateWindowsZOrder();

        const auto it = m_windowLayers.find(hWnd);

        if (it == m_windowLayers.end())
            return;

        const LayerId layerId = it->second;

        m_windowLayers.erase(hWnd);
        m_layers[layerId].erase(hWnd);

        if (m_layers[layerId].empty())
            DeleteLayer(layerId);
    }

    void WindowManager::WindowForegroundCb(const WindowMonitor::WindowInfo& wi)
    {
        if (wi.hWnd == m_hWndOverlay)
            return;

        FOCA_LOG_DEBUG("WindowForegroundCb: New window:");
        DebugPrintInfo(wi);

        FOCA_ASSERT(m_windowLayers.contains(wi.hWnd), "WindowForegroundCb: Foreground window not in a layer.");

        auto it = m_windowLayers.find(wi.hWnd);

        LayerId layer;
        if (it == m_windowLayers.end())
        {
            layer = -1; // overflow to max since fuckass stl limits don't wanna work
            FOCA_LOG_ERROR("WINDOW WITHOUT LAYER LEAKED INSIDE WindowForegroundCb.");
        }
        else
            layer = it->second;

        FOCA_LOG_DEBUG(
            "Layer={} IsUserWindow={} tracked={}, root={:#x}, owner={:#x}",
            layer,
            reinterpret_cast<std::uintptr_t>(wi.hWnd),
            m_wmon.IsUserWindow(wi.hWnd),
            m_wmon.IsTrackedWindow(wi.hWnd),
            reinterpret_cast<std::uintptr_t>(::GetAncestor(wi.hWnd, GA_ROOT)),
            reinterpret_cast<std::uintptr_t>(::GetWindow(wi.hWnd, GW_OWNER)));

        FOCA_LOG_DEBUG("");

        HWND focused = wi.hWnd;

        UpdateLayerZOrder(wi.hWnd);
    }

    void WindowManager::DebugPrintInfoVector(const std::vector<WindowMonitor::WindowInfo>& wiv) const
    {
        for (const auto& wi : wiv)
        {
            DebugPrintInfo(wi);
        }
    }

    void WindowManager::DebugPrintInfo(const WindowMonitor::WindowInfo& wi) const
    {
        const auto it = m_windowLayers.find(wi.hWnd);

        if (it == m_windowLayers.end())
        {
            FOCA_LOG_DEBUG(
                "L: <none> WindowInfo: hWnd={}, title='{}', processId={}, className='{}', executablePath='{}'",
                static_cast<void*>(wi.hWnd),
                std::string(wi.title.begin(), wi.title.end()),
                wi.processId,
                std::string(wi.className.begin(), wi.className.end()),
                std::string(wi.executablePath.begin(), wi.executablePath.end())
            );

            return;
        }

        FOCA_LOG_DEBUG(
            "L: {} WindowInfo: hWnd={}, title='{}', processId={}, className='{}', executablePath='{}'",
            static_cast<uint64_t>(it->second),
            static_cast<void*>(wi.hWnd),
            std::string(wi.title.begin(), wi.title.end()),
            wi.processId,
            std::string(wi.className.begin(), wi.className.end()),
            std::string(wi.executablePath.begin(), wi.executablePath.end())
        );
    }
}
