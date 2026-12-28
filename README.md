# Foca

Foca dims the windows in the background so you can focus on your work. It runs on Windows 10 (version 1809 or later) and Windows 11.

![The Foca settings app in focus, with a code editor and a browser dimmed behind it](docs/foca.png)

<sub>The desktop is black but the windows still have a colorful Mica tint, thanks to my other tool, [Mica Color Changer](https://github.com/yJohannes/MicaColorChanger).</sub>

Each window starts in its own layer, and everything outside the focused window's layer is dimmed. Put windows in the same layer to keep them visible together.

Only the small overlay program has to run in the background. In Task Manager, it normally shows 0-0.1% CPU and about 1.5 MB of memory.

| Shortcut | What it does |
|---|---|
| **Ctrl + Shift + left click** another window | Adds it to the layer you're working in, or takes it out |
| **Ctrl + Shift + right click** another window | Splits up its layer |
| *Not set* | Adds the window you're using to the layer of the window you used before it, or takes it out |
| **Ctrl + Alt + T** | Turns the dimming on or off |
| **Ctrl + Alt + Q** | Quits the overlay |

In the window you're using, and where the dimming is off, Ctrl + Shift + click works as usual in the program.

The keyboard shortcuts can be set and changed in the settings app. You can also manage layers there.

## Projects

| Folder | Contents |
|---|---|
| [`Foca.Overlay`](Foca.Overlay/README.md) | The overlay (C++). Follows the open windows, keeps the layers and does the dimming |
| [`Foca.Gui`](Foca.Gui/README.md) | The settings app (C#, WinUI 3) |
| [`Foca.Contract`](Foca.Contract/README.md) | Sample JSON that the tests of both programs check, so the two keep understanding each other |
| `Foca.Package` | The MSIX package that installs both, and the installer for the GitHub releases |

The programs talk over a named pipe. The overlay keeps running when the settings app is closed.

## Build and run

You need Visual Studio 2026 with the tools for C++ desktop and WinUI application development.

1. Clone the repository with its submodules:

   ```
   git clone --recurse-submodules https://github.com/yJohannes/Foca.git
   ```

2. Open `Foca.slnx`, choose **x64**, set `Foca.Package` as the startup project and start it. A debug build is installed as **Foca Dev**, next to the real Foca if you have it. Quit the real one first, because only one overlay can run at a time.

If a pull changes the version of a submodule, run `git submodule update --init --recursive`.

## Tests

Run the overlay's tests by starting the `Foca.Overlay.Tests` project, and the settings app's tests from the repository's root:

```
dotnet test Foca.Gui/tests/Foca.Gui.Tests/Foca.Gui.Tests.csproj
```

When you change a setting or a method that both programs use, change `Foca.Contract` first. Then the tests show what is left to do on each side.

## License

Foca is under the [MIT license](LICENSE). The libraries it uses have their own, listed in [THIRD-PARTY-NOTICES.txt](Foca.Package/THIRD-PARTY-NOTICES.txt).
