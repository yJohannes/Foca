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

    void WindowManager::SetZOrder(HWND hWnd, HWND insertAfter)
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

            m_zOrder.emplace_back(WindowMonitor::GetWindowInfo(hWnd));
        }
    }


    void WindowManager::UpdateLayerZOrder(HWND focused)
    {
        FOCA_ASSERT(focused != nullptr, "focused is nullptr");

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
        FOCA_ASSERT(hWnd != nullptr, "hWnd is nullptr.");

        LayerId id = m_layerIdCounter++;
        SetLayer(hWnd, id);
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

    std::unordered_map<LayerId, std::unordered_set<HWND>>
        WindowManager::GetLayers() const
    {
        return m_layers;
    }

    const WindowMonitor& WindowManager::GetWindowMonitor() const
    {
        return m_wmon;
    }

    std::vector<LayerId> WindowManager::GetLayerIdsInZOrder() const
    {
        std::vector<LayerId> result;
        std::unordered_set<LayerId> seen;

        result.reserve(m_zOrder.size());

        for (const WindowMonitor::WindowInfo& wi : m_zOrder)
        {
            const LayerId layerId = m_windowLayers.at(wi.hWnd);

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
            "Trying to get windows from a layer that doesn't exist."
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
        UpdateWindowsZOrder();

        //DebugPrintInfoVector(m_wmon.GetWindows());

        FOCA_LOG_DEBUG("WindowAddedCb Before new layer:");

        for (const auto& [layerId, hWnds] : m_layers)
        {
            FOCA_LOG_DEBUG("Windows in layerId={}:", layerId);

            for (auto it = hWnds.begin(); it != hWnds.end(); ++it)
            {
                auto wi = m_wmon.GetWindowInfo(*it);

                FOCA_LOG_DEBUG(
                    "hWnd='{:#x}', title='{}'",
                    reinterpret_cast<std::uintptr_t>(wi.hWnd),
                    std::string(wi.title.begin(), wi.title.end()));
            }
        }

        NewLayer(wi.hWnd);

        FOCA_LOG_DEBUG("WindowAddedCb after new layer:");

        for (const auto& [layerId, hWnds] : m_layers)
        {
            FOCA_LOG_DEBUG("Windows in layerId={}:", layerId);

            for (auto it = hWnds.begin(); it != hWnds.end(); ++it)
            {
                auto wi = m_wmon.GetWindowInfo(*it);

                FOCA_LOG_DEBUG(
                    "hWnd='{:#x}', title='{}'",
                    reinterpret_cast<std::uintptr_t>(wi.hWnd),
                    std::string(wi.title.begin(), wi.title.end()));
            }
        }

        UpdateLayerZOrder(wi.hWnd);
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

        FOCA_LOG_DEBUG("New Foreground Window:");
        DebugPrintInfo(wi);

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
