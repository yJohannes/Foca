#pragma once

#include <cstdint>
#include <mutex>
#include <string>

#include "Ipc/RpcServer.h"


namespace Foca::Windowing
{
    class WindowManager;
    struct LayersSnapshot;
}

namespace Foca::Overlay
{
    class OverlayController;

    /// What the GUI can ask the overlay to do, and what the overlay tells the GUI.
    /// The method names and the JSON must match Foca.Gui/src/Ipc.
    class OverlayRpc
    {
    public:
        /// The controller and the window manager must outlive this object.
        OverlayRpc(
            OverlayController& controller,
            Windowing::WindowManager& window_manager,
            std::wstring pipe_name = L"Foca");
        ~OverlayRpc();

        OverlayRpc(const OverlayRpc&) = delete;
        OverlayRpc& operator=(const OverlayRpc&) = delete;

        /// Call after the controller has started, on the same thread.
        bool Start();

        /// Stop the controller first: the pipe thread can be waiting for its window, and
        /// the window event thread uses this object.
        void Stop();

        /// Tells the GUI that the user quit all of Foca, so it closes too.
        /// Call it from any thread, before Stop(). Does nothing if the GUI isn't running.
        void NotifyQuit();

    private:
        using Json = Foca::Ipc::RpcServer::Json;

        void RegisterMethods();
        Json BuildLayers();
        void PublishLayers();

        OverlayController& controller_;
        Windowing::WindowManager& window_manager_;

        std::mutex rev_mutex_; // guards rev_, see BuildLayers
        std::uint64_t rev_ = 0;

        // Keep this the LAST member, so the pipe thread stops before the rest goes away.
        Foca::Ipc::RpcServer server_;
    };

    /// The layers as the GUI expects them. Windows are plain integers.
    Foca::Ipc::RpcServer::Json LayersToJson(const Windowing::LayersSnapshot& snapshot, std::uint64_t rev);
}
