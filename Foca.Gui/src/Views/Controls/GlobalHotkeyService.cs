using System;
using System.Runtime.InteropServices;

namespace Foca.Views.Controls;

[Flags]
public enum HotkeyModifiers : uint
{
    None = 0x0000,
    Alt = 0x0001,
    Control = 0x0002,
    Shift = 0x0004,
    Win = 0x0008,
    NoRepeat = 0x4000
}

public static class GlobalHotkeyService
{
    /// <summary>
    /// Must be set once after your main window has been created.
    /// </summary>
    public static nint WindowHandle { get; set; }

    public static bool IsInitialized => WindowHandle != IntPtr.Zero;

    public static bool Register(int id, Hotkey hotkey, bool noRepeat = true)
    {
        EnsureInitialized();

        return RegisterHotKey(
            WindowHandle,
            id,
            GetModifiers(hotkey, noRepeat),
            (uint)hotkey.Key);
    }

    public static void Unregister(int id)
    {
        if (!IsInitialized)
            return;

        UnregisterHotKey(WindowHandle, id);
    }

    /// <summary>
    /// Returns true if the hotkey is available to be registered.
    /// </summary>
    public static bool IsAvailable(Hotkey hotkey)
    {
        EnsureInitialized();

        const int TestId = 0x7FFF;

        bool success = RegisterHotKey(
            WindowHandle,
            TestId,
            GetModifiers(hotkey, true),
            (uint)hotkey.Key);

        if (!success)
            return false;

        UnregisterHotKey(WindowHandle, TestId);
        return true;
    }

    private static HotkeyModifiers GetModifiers(
        Hotkey hotkey,
        bool noRepeat)
    {
        HotkeyModifiers modifiers = HotkeyModifiers.None;

        if (hotkey.Ctrl)
            modifiers |= HotkeyModifiers.Control;

        if (hotkey.Alt)
            modifiers |= HotkeyModifiers.Alt;

        if (hotkey.Shift)
            modifiers |= HotkeyModifiers.Shift;

        if (hotkey.Win)
            modifiers |= HotkeyModifiers.Win;

        if (noRepeat)
            modifiers |= HotkeyModifiers.NoRepeat;

        return modifiers;
    }

    private static void EnsureInitialized()
    {
        if (!IsInitialized)
            throw new InvalidOperationException(
                "GlobalHotkeyService.WindowHandle has not been initialized.");
    }

    [DllImport("user32.dll", SetLastError = true)]
    private static extern bool RegisterHotKey(
        nint hWnd,
        int id,
        HotkeyModifiers fsModifiers,
        uint vk);

    [DllImport("user32.dll", SetLastError = true)]
    private static extern bool UnregisterHotKey(
        nint hWnd,
        int id);
}