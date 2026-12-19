#pragma once

#include "Core/Audio.h"
#include "Core/SingleInstance.h"
#include "Input/InputManager.h"
#include "Overlay/OverlayController.h"
#include "Overlay/OverlayRpc.h"
#include "Windowing/Tracking/WindowManager.h"
#include "TrayIcon.h"


namespace Foca
{
    class App
    {
    public:
        explicit App(HINSTANCE hinstance);
        ~App();

        App(const App&) = delete;
        App& operator=(const App&) = delete;

        int Run();

    private:
        // Process-wide setup that must happen before any other member is built.
        struct Bootstrap
        {
            Bootstrap();
            ~Bootstrap();

            Bootstrap(const Bootstrap&) = delete;
            Bootstrap& operator=(const Bootstrap&) = delete;
        };

        bool Initialize();
        void Shutdown();
        void SetupAudio();
        void SetupTray();
        void OpenSettings();
        void RequestQuit(); // Closes the GUI too.
        int RunMessageLoop();

        HINSTANCE hinstance_;
        DWORD main_thread_id_;
        bool shut_down_{false};

        Bootstrap bootstrap_; // initialize bootstrap first
        Core::SingleInstance instance_;

        // Each object comes after the ones it uses. Members are destroyed in reverse order,
        // so nothing is used after it is gone. Creating them does nothing visible: a second
        // instance creates them too and exits without starting them. Initialize() starts
        // them and Shutdown() stops them.
        Audio audio_;
        Windowing::WindowManager window_manager_;
        Overlay::OverlayController overlay_controller_{window_manager_};
        Overlay::OverlayRpc overlay_rpc_{overlay_controller_, window_manager_};
        Input::InputManager input_manager_{window_manager_, audio_};
        TrayIcon tray_;
    };
}
