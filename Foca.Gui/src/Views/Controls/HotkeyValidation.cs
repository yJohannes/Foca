using System;
using System.ComponentModel;
using System.Runtime.InteropServices;
using WinUI3Localizer;

using Windows.System;

namespace Foca.Views.Controls;

/// <summary>
/// Result of validating a hotkey.
/// </summary>
public enum HotkeyValidationResult
{
    Valid,

    /// <summary>
    /// Only Ctrl, Alt, Shift or Win was pressed.
    /// </summary>
    ModifierOnly,

    /// <summary>
    /// A non-modifier key was pressed without any modifiers
    /// while AllowSingleKey is false.
    /// </summary>
    MissingModifier,

    /// <summary>
    /// Reserved by Windows and can never be used.
    /// </summary>
    Reserved,

    /// <summary>
    /// Another application already owns this hotkey.
    /// </summary>
    AlreadyRegistered,

    /// <summary>
    /// Another action in this app uses this hotkey.
    /// </summary>
    UsedElsewhere,

    /// <summary>
    /// Windows rejected the hotkey for another reason.
    /// </summary>
    RegistrationFailed,
}

public static class HotkeyValidation
{
    private const uint MOD_ALT = 0x0001;
    private const uint MOD_CONTROL = 0x0002;
    private const uint MOD_SHIFT = 0x0004;
    private const uint MOD_WIN = 0x0008;
    private const uint MOD_NOREPEAT = 0x4000;

    private const int ERROR_HOTKEY_ALREADY_REGISTERED = 1409;

    [DllImport("user32.dll", SetLastError = true)]
    private static extern bool RegisterHotKey(
        IntPtr hWnd,
        int id,
        uint fsModifiers,
        uint vk);

    [DllImport("user32.dll", SetLastError = true)]
    private static extern bool UnregisterHotKey(
        IntPtr hWnd,
        int id);

    public static HotkeyValidationResult Validate(
        Hotkey hotkey,
        bool allowSingleKey = false)
    {
        if (IsModifierKey(hotkey.Key))
            return HotkeyValidationResult.ModifierOnly;

        bool hasModifier =
            hotkey.Ctrl ||
            hotkey.Alt ||
            hotkey.Shift ||
            hotkey.Win;

        if (!allowSingleKey && !hasModifier)
            return HotkeyValidationResult.MissingModifier;

        if (IsReserved(hotkey))
            return HotkeyValidationResult.Reserved;

        if (IsAvailable(hotkey, out int error))
            return HotkeyValidationResult.Valid;

        return error == ERROR_HOTKEY_ALREADY_REGISTERED
            ? HotkeyValidationResult.AlreadyRegistered
            : HotkeyValidationResult.RegistrationFailed;
    }

    private static bool IsAvailable(Hotkey hotkey, out int error)
    {
        uint modifiers = GetModifiers(hotkey);
        uint vk = (uint)hotkey.Key;

        // The ID only needs to be unique for this temporary registration.
        int id = Environment.TickCount;

        if (id == 0)
            id = 1;

        if (RegisterHotKey(
                IntPtr.Zero,
                id,
                modifiers | MOD_NOREPEAT,
                vk))
        {
            // Registration succeeded, so the hotkey is available.
            // Immediately release our temporary registration.
            UnregisterHotKey(IntPtr.Zero, id);

            error = 0;
            return true;
        }

        error = Marshal.GetLastWin32Error();
        return false;
    }

    private static uint GetModifiers(Hotkey hotkey)
    {
        uint modifiers = 0;

        if (hotkey.Ctrl)
            modifiers |= MOD_CONTROL;

        if (hotkey.Alt)
            modifiers |= MOD_ALT;

        if (hotkey.Shift)
            modifiers |= MOD_SHIFT;

        if (hotkey.Win)
            modifiers |= MOD_WIN;

        return modifiers;
    }

    public static string GetErrorMessage(HotkeyValidationResult result)
    {
        var l = Localizer.Get();

        return result switch
        {
            HotkeyValidationResult.ModifierOnly        => l.GetLocalizedString("/HotkeyPicker/HotkeyValidationResultModifierOnly"),
            HotkeyValidationResult.MissingModifier     => l.GetLocalizedString("/HotkeyPicker/HotkeyValidationResultMissingModifier"),
            HotkeyValidationResult.Reserved            => l.GetLocalizedString("/HotkeyPicker/HotkeyValidationResultReserved"),
            HotkeyValidationResult.AlreadyRegistered   => l.GetLocalizedString("/HotkeyPicker/HotkeyValidationResultAlreadyRegistered"),
            HotkeyValidationResult.UsedElsewhere       => l.GetLocalizedString("/HotkeyPicker/HotkeyValidationResultUsedElsewhere"),
            HotkeyValidationResult.RegistrationFailed  => l.GetLocalizedString("/HotkeyPicker/HotkeyValidationResultRegistrationFailed"),
            _ => string.Empty
        };
    }

    public static bool IsModifierKey(VirtualKey key)
    {
        return key is
            VirtualKey.Control or
            VirtualKey.LeftControl or
            VirtualKey.RightControl or

            VirtualKey.Menu or
            VirtualKey.LeftMenu or
            VirtualKey.RightMenu or

            VirtualKey.Shift or
            VirtualKey.LeftShift or
            VirtualKey.RightShift or

            VirtualKey.LeftWindows or
            VirtualKey.RightWindows;
    }

    public static bool IsReserved(Hotkey hotkey)
    {
        // Ctrl+Alt+Del (Secure Attention Sequence)
        return hotkey.Ctrl &&
               hotkey.Alt &&
               hotkey.Key == VirtualKey.Delete;
    }
}
