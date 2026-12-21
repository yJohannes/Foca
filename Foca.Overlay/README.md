# Foca.Overlay

The overlay for Foca, which dims background windows so you can focus on your work.

This program (C++20, Win32) follows the open windows, groups them into layers and keeps a dimming window just below the focused layer. It runs in the background with an icon in the notification area. The settings app ([`Foca.Gui`](../Foca.Gui/README.md)) starts it and changes its settings, but the overlay keeps running without it.

## Requirements

- Windows 10 version 1809 or later
- Visual Studio 2026 with the C++ desktop tools

## Build and run

**The whole of Foca:** see the [main README](../README.md).

**Only the overlay:** open `Foca.Overlay.slnx`, choose x64 and start `Foca.Overlay`. To build it from the Developer Command Prompt:

```
msbuild Foca.Overlay.slnx -p:Configuration=Debug -p:Platform=x64
```

The program is then in `x64/Debug`. Only one overlay can run at a time, so quit the old one first. **Settings** in the tray menu opens the settings app only when Foca is installed as a package.

The first build downloads spdlog and GoogleTest if they are missing.

## Projects

| Project | Contents |
|---|---|
| `Foca.Overlay.Core` | Everything in `src` except `main.cpp`, as a static library. **Add new source files here** |
| `Foca.Overlay` | The program: `main.cpp` and the icon |
| `Foca.Overlay.Tests` | The tests, which use the same library |

## Tests

Start the `Foca.Overlay.Tests` project, or run the program it builds:

```
tests\Foca.Overlay.Tests\x64\Debug\Foca.Overlay.Tests.exe
```

The tests never touch your real settings or a running overlay. The `Contract` tests check that the overlay and the settings app use the same JSON, which is in [`Foca.Contract`](../Foca.Contract/README.md).

## Where things are

| Folder | Contents |
|---|---|
| `src/App` | Creates, starts and stops everything else. The tray icon |
| `src/Overlay` | The overlay windows, one for each screen, and their backdrop, the hidden window that handles the keyboard shortcuts and quitting, the controller that applies settings and decides when they are visible, and the methods the settings app can call |
| `src/Windowing/Model` | Which windows are in which layer, and details of a window such as its title and program |
| `src/Windowing/Policy` | Which windows count, and the order they should be in on each screen |
| `src/Windowing/Tracking` | Follows the open windows and the focus, and updates the layers |
| `src/Windowing/Win32` | The calls to Windows that move windows and report changes |
| `src/Input` | The mouse hook for Ctrl + Shift + click |
| `src/Ipc` | JSON-RPC server on a named pipe |
| `src/Settings` | Reads its part of the settings file, and applies the changes the settings app sends |
| `src/Theme`, `src/Core` | Light and dark mode, log, file locations and small helpers |
| `external` | Libraries: spdlog and GoogleTest (submodules) and nlohmann/json |

## Threads

| Thread | Work |
|---|---|
| Main | The overlay windows, the keyboard shortcuts and the mouse hook |
| Window events | Hears from Windows when a window opens, closes, is minimized or gets the focus |
| Pipe | Receives calls from the settings app |
| Tray | The tray icon and its menu |

Only the main thread may change the overlay windows or their settings. Other threads ask for it, as `OverlayController::QueueSettingsPatch` does.

## Settings, logs and crash dumps

Both are in `%LocalAppData%\Foca`. For the installed app, Windows may keep them in the package's own folder instead. The overlay reads the settings file once, when it starts. After that, the settings app sends the changes over the pipe and saves the file itself.

If the overlay crashes, it saves a minidump in `CrashDumps` next to the logs and names it in the log. Only the newest five are kept. Open one in Visual Studio with the matching `.pdb` files to see where it crashed.

Debug builds log everything, including window titles. Release builds leave out the details, because titles can be private. So log a title only with `FOCA_LOG_DEBUG` or `FOCA_LOG_TRACE`.
