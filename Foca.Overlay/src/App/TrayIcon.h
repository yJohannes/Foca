#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shellapi.h>

#include <atomic>
#include <functional>
#include <string>
#include <thread>
#include <vector>


namespace Foca
{
    // System tray icon + context menu, fully owned by the overlay process.
    //
    // Usage:
    //   TrayIcon tray;
    //   tray.SetIcon(hIcon);
    //   tray.SetTooltip(L"Foca");
    //   tray.AddItem([] { return L"Settings"; },  [] { ... });
    //   tray.AddSeparator();
    //   tray.AddItem([] { return L"Quit Foca"; }, [] { ... });
    //   tray.Start();            // spawns its own thread with a message loop
    //   ...
    //   tray.Stop();             // (also called by the destructor)
    //
    // Configure everything BEFORE Start(). Callbacks run on the tray thread,
    // so keep them short and thread-safe (set an atomic flag, signal an event,
    // PostThreadMessage to your main thread, ShellExecute, etc.).
    class TrayIcon {
    public:
        using Action = std::function<void()>;
        using Text   = std::function<std::wstring()>;  // asked each time the menu opens

        TrayIcon();
        ~TrayIcon();

        TrayIcon(const TrayIcon&)            = delete;
        TrayIcon& operator=(const TrayIcon&) = delete;

        // Configuration (call before Start)
        TrayIcon& SetIcon(HICON icon);                 // not owned; must outlive the tray
        TrayIcon& SetTooltip(std::wstring tooltip);
        TrayIcon& SetDefaultAction(Action action);     // left click / Enter on the icon
        TrayIcon& AddItem(Text text, Action action);
        TrayIcon& AddSeparator();

        bool Start();   // returns false if the window/icon could not be created
        void Stop();    // don't join from inside a callback; this is handled safely

    private:
        struct Item {
            Text         text;
            Action       action;
            bool         separator = false;
        };

        static LRESULT CALLBACK WindowProc(HWND, UINT, WPARAM, LPARAM);
        LRESULT HandleMessage(HWND, UINT, WPARAM, LPARAM);

        void ThreadMain(void* ready_promise);
        bool AddIcon();
        void RemoveIcon();
        void ShowMenu(POINT anchor);

        HWND                hwnd_ = nullptr;
        HICON               icon_ = nullptr;
        std::wstring        tooltip_;
        Action              default_action_;
        std::vector<Item>   items_;
        UINT                taskbar_created_msg_ = 0;
        bool                menu_open_ = false;
        std::thread         thread_;
        std::atomic<bool>   running_{false};
    };
}
