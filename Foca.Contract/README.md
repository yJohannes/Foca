# Foca.Contract

Sample JSON that the GUI (C#) and the overlay (C++) must agree on. The tests of both projects read these files, so a setting or method that is renamed on only one side fails a test.

| File | Contents |
|---|---|
| `settings.default.json` | The settings file with every default value |
| `settings.custom.json` | The same file with every value changed. Nothing in it may be a default, so a setting that isn't read is noticed |
| `settings.options.json` | Every option of the settings that have a fixed list |
| `rpc.json` | Every method the GUI calls, with example parameters and the answer, and every notification the overlay sends |

When you add or rename something, change it here first. Then the tests show what is left to do on each side. The overlay's tests check only `overlay`, the hotkeys and the language, because the overlay ignores the rest of the file.

The overlay doesn't support `toggle_click_through` yet, so its tests leave that hotkey out.
