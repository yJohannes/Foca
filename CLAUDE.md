# CLAUDE.md

Foca dims the windows in the background. An overlay (C++20, Win32) does the dimming and a settings app (C#, WinUI 3) controls it over a named pipe.

Read the README of the part you work on first. They explain the folders, the threads and how to run things: [Foca](README.md), [Foca.Overlay](Foca.Overlay/README.md), [Foca.Gui](Foca.Gui/README.md), [Foca.Contract](Foca.Contract/README.md).

## Build and test

From the root of the repository, in Git Bash. `msbuild` isn't on the PATH, so find it first:

```bash
MSBUILD="$("/c/Program Files (x86)/Microsoft Visual Studio/Installer/vswhere.exe" -latest -find 'MSBuild\**\Bin\MSBuild.exe' | head -1)"

# The overlay and its tests
"$MSBUILD" Foca.Overlay/Foca.Overlay.slnx -p:Configuration=Debug -p:Platform=x64 -m -v:m -nologo
Foca.Overlay/tests/Foca.Overlay.Tests/x64/Debug/Foca.Overlay.Tests.exe
Foca.Overlay/tests/Foca.Overlay.Tests/x64/Debug/Foca.Overlay.Tests.exe --gtest_filter='Contract.*'

# The tests of the settings app. They don't compile the pages, so build the app too after changing XAML
dotnet test Foca.Gui/tests/Foca.Gui.Tests/Foca.Gui.Tests.csproj
dotnet build Foca.Gui/Foca.Gui.csproj -p:Platform=x64

# Everything, with the MSIX package
"$MSBUILD" Foca.slnx -restore -p:Configuration=Debug -p:Platform=x64 -m -v:m -nologo
```

- Builds have no warnings. Keep it that way.
- A build fails if it has to replace a program that is running. Ask before closing Foca, because it may be in use.
- The tests don't need Foca to be closed, and never touch the real settings.

## Changing both programs

`Foca.Contract` holds the JSON the two programs agree on. Change it first. The settings app owns the settings file, and the overlay reads only the part it uses: `overlay`, the hotkeys and the language. A change is sent as JSON with only what changed, and both programs merge it into their settings, so a setting needs no code to apply it. For a new setting that is:

- `settings.default.json` and `settings.custom.json`
- `AppSettings.cs` and `SettingsPatch.cs` in the settings app
- If the overlay uses it: the struct, `from_json` and the list for writing in the overlay's `AppSettings.h` and `.cpp`, with the same default value, and `OverlayController::ApplyQueuedSettingsPatches` if the overlay has to react to a change
- The page, its view model and the texts in both languages

`Screens.cs` and `Win32WindowSystem.cpp` must also give a screen the same id.

## Code style

- **C++:** `snake_case` for variables and constants (`log_level`, not `kLevel`), `name_` for private members, `PascalCase` for types, functions and folders, also for abbreviations (`Ipc`, not `IPC`).
- **C#:** the usual .NET style, with `_name` for private fields. Test names are sentences: `A_change_writes_only_that_setting`.
- Write comments and texts in plain, short English. Comments explain why, not what.
- Source files have CRLF line endings, and some start with a BOM. Keep both as they are.
- Add a test when it can catch a real mistake. Overlay logic is tested without a desktop, through `IWindowSystem` and the planners in `src/Windowing/Policy`.

## Easy to forget

- New C++ files go into `Foca.Overlay.Core.vcxproj` and its `.filters` file. New overlay tests go into `Foca.Overlay.Tests.vcxproj`.
- List Windows libraries in the project settings, not with `#pragma comment(lib, ...)`.
- A new library needs an entry in `Foca.Package/THIRD-PARTY-NOTICES.txt` and in `Foca.Gui/src/Services/Libraries.cs`.
- The settings app's tests compile its sources directly. List a new file in `src/Services` in their `.csproj` if a test uses it.
- `WindowManager` has rules about its lock. Read the comment at the top of `WindowManager.h` before changing it.
- Window titles are private. Log them only with `FOCA_LOG_DEBUG` or `FOCA_LOG_TRACE`.

## Decisions

These are on purpose, so don't "fix" them:

- Each screen has its own overlay, and using one screen doesn't change what is lit on another. The shortcut that turns the dimming on or off works on all screens.
- Nothing is dimmed while no window has the focus, or on a screen where every window is minimized.
- A screen that hasn't been used yet lights its topmost window.
- The dimming fades when it turns on or off, but not when another window gets the focus. Only Foca's own setting turns fading off, not "Animation effects" in the settings of Windows.
- Windows shows an auto-hidden taskbar when the last window is minimized. Foca leaves that alone.
- Windows keeps programs that run as administrator, such as Device Manager, out of Foca's reach. Foca goes around it to put the overlay below them. If that fails, nothing is dimmed on that screen while such a window has the focus. Foca can't move their windows, so they can't be in a layer, neither with Ctrl+Shift+click nor in the settings app. The settings app marks them with a shield.
- A debug build is packaged as its own app, "Foca Dev", so it can be installed next to the real one. Only one overlay runs at a time, because both use the same pipe and shortcuts.
- Foca has no update check as of now. The Microsoft Store updates it.
- Foca has no sounds and no AI libraries. `Foca.Gui.csproj` leaves out the ones that come with the Windows App SDK.
- Foca doesn't use the network, and the About page promises that.

## Git

- Work happens on `dev`. Bigger features get their own branch from `dev`, such as `feature/multimonitor`.
- `main` has only released versions. At a release, `dev` is merged into `main`. When `main` is pushed with a new version in `Package.appxmanifest`, `.github/workflows/release.yml` builds it, installs it once to test the installer (`Foca.Package/Setup.iss`), tags it, such as `v1.0.0`, and makes a GitHub release.
- Commit messages look like `fix(overlay): sleep until a window event arrives`. The types in use are `feat`, `fix`, `refactor`, `chore`, `docs` and `test`, and the scopes `overlay`, `gui` and `package`.
- Don't commit or push unless asked. Suggest a commit message instead.
