using System.Collections.Generic;
using System.Text.Json.Serialization;
using Windows.System;

namespace Foca.Settings;

public sealed record Hotkey
{
    public bool Ctrl { get; init; }

    public bool Shift { get; init; }

    public bool Alt { get; init; }

    public bool Win { get; init; }

    // The settings file and the overlay use the key code, not its name.
    [JsonConverter(typeof(JsonNumberEnumConverter<VirtualKey>))]
    public VirtualKey Key { get; init; }

    /// <summary>The text shown to the user, such as "Ctrl + Alt + Q".</summary>
    public override string ToString() => string.Join(" + ", GetKeyNames());

    public string[] GetKeyNames()
    {
        List<string> parts = [];

        if (Ctrl) parts.Add("Ctrl");
        if (Shift) parts.Add("Shift");
        if (Alt) parts.Add("Alt");
        if (Win) parts.Add("Win");

        parts.Add(GetFriendlyKeyName(Key));

        return [.. parts];
    }

    private static string GetFriendlyKeyName(VirtualKey key)
    {
        return key switch
        {
            VirtualKey.Escape => "Esc",
            VirtualKey.Enter => "Enter",
            VirtualKey.Back => "Backspace",

            VirtualKey.PageUp => "Page Up",
            VirtualKey.PageDown => "Page Down",

            VirtualKey.Insert => "Ins",
            VirtualKey.Delete => "Del",

            VirtualKey.Snapshot => "Print Screen",

            VirtualKey.CapitalLock => "Caps Lock",

            VirtualKey.Left => "←",
            VirtualKey.Right => "→",
            VirtualKey.Up => "↑",
            VirtualKey.Down => "↓",

            VirtualKey.Number0 => "0",
            VirtualKey.Number1 => "1",
            VirtualKey.Number2 => "2",
            VirtualKey.Number3 => "3",
            VirtualKey.Number4 => "4",
            VirtualKey.Number5 => "5",
            VirtualKey.Number6 => "6",
            VirtualKey.Number7 => "7",
            VirtualKey.Number8 => "8",
            VirtualKey.Number9 => "9",

            VirtualKey.Add => "+",
            VirtualKey.Subtract => "-",
            VirtualKey.Multiply => "*",
            VirtualKey.Divide => "/",

            VirtualKey.Stop => ".",

            _ => key.ToString()
        };
    }
}
