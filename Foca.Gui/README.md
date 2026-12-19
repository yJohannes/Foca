# Foca.Gui

The settings app for Foca, which dims background windows so you can focus on your work.

Foca has two programs. The overlay (`Foca.Overlay`, C++) does the dimming. This app (C#, WinUI 3) starts and stops the overlay, changes its settings and groups windows into layers. They talk over a named pipe, and the overlay keeps running when this app is closed.

## Requirements

- Windows 10 version 1809 or later
- Visual Studio with the WinUI application development tools, or a recent .NET SDK
- The .NET 8 runtime, for running the app and the tests
- The Windows App SDK 2.0 runtime, for running the app without installing it

## Build and run

**The whole of Foca:** clone the main Foca repository with its submodules, open `Foca.slnx`, choose x64 and start `Foca.Package`. Building the overlay also needs the C++ desktop tools. Launch on startup only works this way, because it belongs to the installed package.

**Only this app:** open `Foca.Gui.slnx`, choose x64 and start the `Foca (Unpackaged)` profile. To build it from the command line:

```
dotnet build Foca.Gui.csproj -p:Platform=x64
```

The app can start the overlay only if it finds it. Without the package, it looks in the main repository for `Foca.Overlay/x64/Debug/Foca.Overlay.exe`, or `Release` for a release build.

## Tests

```
dotnet test tests/Foca.Gui.Tests/Foca.Gui.Tests.csproj
```

The tests need neither the overlay nor a window, and never touch your real settings.

`ContractTests` checks that the app and the overlay use the same JSON. It reads the samples in `Foca.Contract` in the main repository, and is skipped if you cloned only this one.

## Where things are

| Folder | Contents |
|---|---|
| `src/Views` | The window, the pages and their controls |
| `src/ViewModels` | What the pages show and do |
| `src/Services` | Dialogs, startup, languages and other parts the view models use |
| `src/Settings` | The settings. Every change goes through `SettingsService`, which also saves them |
| `src/Ipc` | The connection to the overlay: sends it the settings and receives the layers |
| `src/Interop` | Windows API functions |
| `src/Core`, `src/Helpers` | Log, file locations and small helpers |
| `Strings` | Texts in English and Finnish |

Settings and logs are stored in `%LocalAppData%\Foca`. For the installed app, Windows may keep them in the package's own folder instead. **Open save folder** on the System page opens the location.

## Adding texts

Add each text to the same file under both `Strings/en-US` and `Strings/fi-FI`. A new file must also be added to the list in `src/Services/LocalizationService.cs`. The tests check both.
