#pragma once

#include <atomic>

#include "Core/SingleInstance.h"
#include "Overlay/OverlayWindow.h"
#include "TrayIcon.h"

#ifdef _DEBUG
#include "DebugGUI/DebugWindowManager.h"
#endif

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
        void SetupTray();
        void OpenSettings();
        void RequestQuit();
        int RunMessageLoop();

        HINSTANCE hinstance_;
        DWORD main_thread_id_;
        std::atomic<bool> quit_requested_{false};
        bool shut_down_{false};

        Bootstrap bootstrap_; // initialize bootstrap first
        Core::SingleInstance instance_;
        Overlay::OverlayWindow overlay_window_;
        TrayIcon tray_;

#ifdef _DEBUG
        // Declared last so it is destroyed first.
        Debug::WindowManager debug_window_manager_;
#endif
    };
}
