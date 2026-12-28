#include "pch.h"
#include "OverlayRpc.h"

#include <utility>

#include "Core/Log.h"
#include "Windowing/Model/Types.h"
#include "Windowing/Policy/ZOrderPlanner.h"
#include "Windowing/Tracking/WindowManager.h"
#include "OverlayController.h"


namespace Foca::Overlay
{
    using Json = Foca::Ipc::RpcServer::Json;

    namespace
    {
        /// null = no window
        HWND ToHwnd(const Json& value)
        {
            if (value.is_null())
                return nullptr;

            return reinterpret_cast<HWND>(static_cast<std::intptr_t>(value.get<std::int64_t>()));
        }

        std::int64_t ToInteger(HWND hwnd)
        {
            return static_cast<std::int64_t>(reinterpret_cast<std::intptr_t>(hwnd));
        }
    }

    OverlayRpc::OverlayRpc(
        OverlayController& controller,
        Windowing::WindowManager& window_manager,
        std::wstring pipe_name)
        : controller_(controller)
        , window_manager_(window_manager)
        , server_(std::move(pipe_name))
    {
        RegisterMethods();
    }

    OverlayRpc::~OverlayRpc()
    {
        Stop();
    }

    bool OverlayRpc::Start()
    {
        window_manager_.SetLayersChangedCallback([this] { PublishLayers(); });
        controller_.SetEnabledChangedCallback([this](bool enabled) { server_.Notify("dimming.changed", Json::array({ enabled })); });
        return server_.Start();
    }

    void OverlayRpc::Stop()
    {
        server_.Stop();
        window_manager_.SetLayersChangedCallback(nullptr);
        controller_.SetEnabledChangedCallback(nullptr);
    }

    void OverlayRpc::NotifyQuit()
    {
        server_.Notify("app.quit", Json::array());
    }

    void OverlayRpc::RegisterMethods()
    {
        server_.Register("ping", [](const Json&) { return "pong"; });

        // The reply is sent before the window closes, because this only asks it to close.
        server_.Register("overlay.close", [this](const Json&)
        {
            if (controller_.RequestClose())
                return true;

            FOCA_LOG_ERROR("overlay.close failed: couldn't ask the window to close.");
            return false;
        });

        server_.Register("dimming.get", [this](const Json&) { return controller_.IsEnabled(); });

        // True means it was accepted. dimming.changed follows when it is done.
        server_.Register("dimming.set", [this](const Json& params)
        {
            return controller_.RequestEnabled(params.at(0).get<bool>());
        });

        // The patch arrives as params[0]. True means it was accepted: the window thread applies it
        // right after, so this thread never waits for the window.
        server_.Register("settings.apply", [this](const Json& params)
        {
            try
            {
                return controller_.QueueSettingsPatch(params.at(0));
            }
            catch (const std::exception& e)
            {
                FOCA_LOG_WARN("settings.apply failed: {}", e.what());
                return false;
            }
        });

        // Built on demand: windows that were open before the overlay started don't trigger a layers.changed.
        server_.Register("layers.get", [this](const Json&) { return BuildLayers(); });

        server_.Register("layers.move_window", [this](const Json& params)
        {
            const HWND hwnd = ToHwnd(params.at(0));

            if (!hwnd)
                return false;

            window_manager_.MoveWindowToExistingLayer(hwnd, params.at(1).get<Windowing::LayerId>());
            window_manager_.ApplyFocusedLayerZOrder();
            return true;
        });

        // Returns the id of the layer the window is in now, or null if it isn't in any.
        server_.Register("layers.new_layer", [this](const Json& params) -> Json
        {
            const HWND hwnd = ToHwnd(params.at(0));

            if (!hwnd)
                return nullptr;

            const auto id = window_manager_.MoveWindowToNewLayer(hwnd);
            window_manager_.ApplyFocusedLayerZOrder();
            return id ? Json(*id) : Json(nullptr);
        });

        // The window gets the focus. It can be null.
        server_.Register("layers.break_layer", [this](const Json& params)
        {
            window_manager_.BreakLayer(ToHwnd(params.at(0)), params.at(1).get<Windowing::LayerId>());
            return true;
        });
    }

    Json OverlayRpc::BuildLayers()
    {
        // Held while reading the layers, so a higher rev always means newer contents.
        std::lock_guard lock(rev_mutex_);

        return LayersToJson(window_manager_.GetLayersSnapshot(), ++rev_);
    }

    void OverlayRpc::PublishLayers()
    {
        Json params = Json::array();
        params.push_back(BuildLayers()); // exactly ONE element: the snapshot object
        FOCA_LOG_DEBUG("layers.changed params: {}", params.dump());
        server_.Notify("layers.changed", params);
    }

    Json LayersToJson(const Windowing::LayersSnapshot& snapshot, std::uint64_t rev)
    {
        Json layers = Json::array();
        Json focused_layer_id = nullptr;

        for (const Windowing::LayerView& layer_view : snapshot.layers_top_to_bottom)
        {
            Json windows = Json::array();

            for (const HWND hwnd : layer_view.windows_top_to_bottom)
            {
                windows.push_back(ToInteger(hwnd));

                if (hwnd == snapshot.focused_hwnd)
                    focused_layer_id = layer_view.id;
            }

            Json layer = Json::object();
            layer["id"] = layer_view.id;
            layer["windows"] = std::move(windows);
            layers.push_back(std::move(layer));
        }

        Json result = Json::object();
        result["rev"] = rev;
        result["focused_window_hwnd"] = ToInteger(snapshot.focused_hwnd); // 0 = none
        result["focused_layer_id"] = std::move(focused_layer_id);
        result["layers"] = std::move(layers);
        return result;
    }
}
