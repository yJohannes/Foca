#include "pch.h"
#include "WindowManager.h"

#include "WindowMonitor.h"
#include "Core/Log.h"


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

    void WindowManager::MakeForeground(HWND hWnd)
    {
        // Force it above literally everything currently on screen...
        ::SetWindowPos(hWnd, HWND_TOPMOST, 0, 0, 0, 0,
            SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);

        // ...then drop the topmost flag, leaving it at the very top
        // of the normal z-order (above whatever was foreground before).
        BOOL result = ::SetWindowPos(hWnd, HWND_NOTOPMOST, 0, 0, 0, 0,
            SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);

        //UpdateWindowsZOrder();
        //FOCA_LOG_DEBUG("Z-ORDER AFTER RAISING WINDOW:");
        //DebugPrintInfo(WindowMonitor::GetWindowInfo(hWnd));
        //FOCA_LOG_DEBUG("IS THE FOLLOWING:");
        //DebugPrintInfoVector(m_zOrder);
        //FOCA_LOG_DEBUG("");
        //FOCA_LOG_DEBUG("");

        if (!result)
        {
            FOCA_LOG_ERROR(
                "SetWindowPos failed for HWND={:#x}, error={}",
                reinterpret_cast<std::uintptr_t>(hWnd),
                ::GetLastError());
        }
    }

    void WindowManager::SetZOrder(HWND hWnd, HWND insertAfter)
    {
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

            m_zOrder.emplace_back(WindowMonitor::GetWindowInfo(hWnd));
        }
    }

    void WindowManager::UpdateLayerZOrder(HWND focused)
    {
        UpdateWindowsZOrder();

        const auto layerIt = m_windowLayers.find(focused);

        if (layerIt == m_windowLayers.end())
            return;

        const LayerId layerId = layerIt->second;
        const auto layerWindowsIt = m_layers.find(layerId);

        if (layerWindowsIt == m_layers.end())
            return;

        const auto& windows = layerWindowsIt->second;

        std::vector<HWND> zOrdered;

        for (const auto& info : m_zOrder)
        {
            if (windows.contains(info.hWnd))
                zOrdered.push_back(info.hWnd);
        }

        if (zOrdered.empty())
            return;

        /*
            * Ensure the focused window is the top of its layer.
            */
        std::erase(zOrdered, focused);
        zOrdered.insert(zOrdered.begin(), focused);

        /*
            * Overlay goes immediately below the entire layer.
            */
        zOrdered.push_back(m_hWndOverlay);

        /*
            * Top -> bottom.
            */
        for (size_t i = 1; i < zOrdered.size(); ++i)
            SetZOrder(zOrdered[i], zOrdered[i - 1]);
    }

    LayerId WindowManager::NewLayer(HWND hWnd)
    {
        LayerId id = m_layerIdCounter++;
        SetLayer(hWnd, id);
        return id;
    }

    void WindowManager::DeleteLayer(LayerId id)
    {
        //if (m_layers.find(id) != std::end)
            //throw std::exception("Tr");

        //SetLayer(hWnd, id);
    }

    void WindowManager::JoinPreviousWindow()
    {
        auto h = m_wmon.GetFocusHistory();
        auto w = m_wmon.GetWindowsMap();

        if (h.size() < 2)
            return;

        const HWND current = h[0];
        const HWND previous = h[1];

        const auto& currentWindow = w.at(current);
        auto& previousWindow = w.at(previous);

        const auto currentLayerIt = m_windowLayers.find(current);
        const auto previousLayerIt = m_windowLayers.find(previous);

        if (currentLayerIt == m_windowLayers.end() ||
            previousLayerIt == m_windowLayers.end())
        {
            return;
        }

        const LayerId currentLayer = currentLayerIt->second;
        const LayerId previousLayer = previousLayerIt->second;

        if (currentLayer == previousLayer)
            return;

        /*
         * Different layers:
         *
         * Merge the entire previous layer into the current layer.
         */
        MergeLayers(currentLayer, previousLayer);

        /*
         * Keep current focused and place the merged layer above
         * the overlay.
         */
        UpdateLayerZOrder(current);

        //SetLayer(previous, m_windowLayers.at(current));

        // Iterate to avoid silent fails where a window was missing
        // Maybe add logging here
        //const auto currentLayerIt = m_windowLayers.find(current);

        //if (currentLayerIt == m_windowLayers.end())
        //    return;

        //SetLayer(previous, currentLayerIt->second);

        ///*
        // * Keep `current` focused. Only modify Z-order.
        // *
        // * current
        // * previous
        // * overlay
        // */
        //SetZOrder(previous, current);
        //SetZOrder(m_hWndOverlay, previous);
    }

    void WindowManager::PopCurrentWindow()
    {
        const auto h = m_wmon.GetFocusHistory();

        if (h.empty())
            return;

        const HWND current = h[0];

        const auto currentLayerIt = m_windowLayers.find(current);

        if (currentLayerIt == m_windowLayers.end())
            return;

        NewLayer(current);

        UpdateLayerZOrder(current);
    }

    void WindowManager::SetLayer(HWND hWnd, LayerId newLayer)
    {
        auto winIt = m_windowLayers.find(hWnd);

        if (winIt != m_windowLayers.end())
        {
            LayerId oldLayer = winIt->second;

            //assert(oldLayer != newLayer && "Cannot merge a layer with itself.");

            m_layers[oldLayer].erase(hWnd);

            if (m_layers[oldLayer].empty())
                m_layers.erase(oldLayer);
        }

        m_layers[newLayer].insert(hWnd);
        m_windowLayers[hWnd] = newLayer;
    }

    //void WindowManager::MergeLayers(LayerId layerA, LayerId layerB)
    //{
    //    assert(layerA != layerB && "Cannot merge a layer with itself.");

    //    auto& a = m_layers[layerA];
    //    auto& b = m_layers[layerB];

    //    a.insert(b.begin(), b.end());
    //    m_layers.erase(layerB);
    //}

    void WindowManager::MergeLayers(LayerId layerA, LayerId layerB)
    {
        assert(layerA != layerB);

        auto& a = m_layers[layerA];
        auto& b = m_layers[layerB];

        for (const HWND hWnd : b)
        {
            a.insert(hWnd);
            m_windowLayers[hWnd] = layerA;
        }

        m_layers.erase(layerB);
    }

    void WindowManager::WindowAddedCb(const WindowMonitor::WindowInfo& wi)
    {
        UpdateWindowsZOrder();

        NewLayer(wi.hWnd);
    }

    void WindowManager::WindowRemovedCb(HWND hWnd)
    {
        UpdateWindowsZOrder();

        const auto it = m_windowLayers.find(hWnd);

        if (it != m_windowLayers.end())
        {
            const LayerId layer = it->second;
            m_windowLayers.erase(hWnd);
            m_layers[layer].erase(hWnd);
        }
    }

    void WindowManager::WindowForegroundCb(const WindowMonitor::WindowInfo& wi)
    {
        if (wi.hWnd == m_hWndOverlay)
            return;

        UpdateWindowsZOrder();

        HWND focused = wi.hWnd;

        if (!m_wmon.IsTrackedWindow(focused)) // should be redundant
            return;

        LayerId layerId = m_windowLayers[focused];
        const auto& windows = m_layers[layerId];

        std::vector<HWND> zOrdered; // top -> bottom, current order

        for (const WindowMonitor::WindowInfo& info : m_zOrder)
        {
            if (windows.contains(info.hWnd))
                zOrdered.push_back(info.hWnd);
        }

        if (zOrdered.empty())
            return; // nothing from this layer is currently visible/tracked

        zOrdered.push_back(m_hWndOverlay);

        // zOrdered[0] is the topmost layer window -- almost certainly `focused`
        // itself, already correctly positioned by Windows' own foreground
        // activation. Leave it untouched and use it as the anchor. Every
        // subsequent window (remaining layer members, then the overlay) gets
        // chained immediately below the previous one via a REAL hWnd, never
        // HWND_TOP/HWND_TOPMOST -- this pulls the whole layer contiguous
        // without any activation-stealing or topmost-band involvement.
        for (size_t i = 1; i < zOrdered.size(); ++i)
            SetZOrder(zOrdered[i], zOrdered[i - 1]);
    }

    //void WindowManager::WindowForegroundCb(const WindowMonitor::WindowInfo& wi)
    //{
    //    FOCA_LOG_DEBUG("New Focused Window: ");
    //    DebugPrintInfo(wi);
    //    FOCA_LOG_DEBUG("");
    //    
    //    // Happens sometimes
    //    if (wi.hWnd == m_hWndOverlay)
    //        return;

    //    UpdateWindowsZOrder();

    //    HWND focused = wi.hWnd;

    //    if (!m_wmon.IsTrackedWindow(focused)) // should be redundant
    //        return;

    //    if (focused == m_hWndOverlay)
    //        return;


    //    LayerId layerId = m_windowLayers[focused];
    //    const auto& windows = m_layers[layerId];

    //    std::vector<HWND> zOrdered; // top -> bottom

    //    for (const WindowMonitor::WindowInfo& wi: m_zOrder)
    //    {
    //        if (windows.contains(wi.hWnd))
    //            zOrdered.push_back(wi.hWnd);
    //    }

    //    zOrdered.push_back(m_hWndOverlay);

    //    FOCA_LOG_DEBUG("Layer windows zOrdered (top -> bottom): ");
    //    for (HWND window : zOrdered)
    //    {
    //        DebugPrintInfo(WindowMonitor::GetWindowInfo(window));
    //    }
    //    FOCA_LOG_DEBUG("");

    //    // Place windows bottom -> top.
    //    // Each new window is inserted immediately after the previously
    //    // placed window, resulting in the desired top -> bottom order.
    //    std::optional<HWND> insertAfter;

    //    for (auto it = zOrdered.begin(); it != zOrdered.end(); ++it)
    //    {
    //        SetZOrder(*it, insertAfter);
    //        insertAfter = *it;
    //    }
    //}

    void WindowManager::DebugPrintInfoVector(const std::vector<WindowMonitor::WindowInfo>& wiv)
    {
        for (const auto& wi : wiv)
        {
            DebugPrintInfo(wi);
        }
    }

    void WindowManager::DebugPrintInfo(const WindowMonitor::WindowInfo& wi)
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
