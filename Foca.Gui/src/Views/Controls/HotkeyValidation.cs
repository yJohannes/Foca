using System;
using System.Runtime.InteropServices;
using WinUI3Localizer;

using Windows.System;

using Foca.Interop;
using Foca.Settings;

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

        return error == Win32.ERROR_HOTKEY_ALREADY_REGISTERED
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

        if (Win32.RegisterHotKey(
                IntPtr.Zero,
                id,
                modifiers | Win32.MOD_NOREPEAT,
                vk))
        {
            // Registration succeeded, so the hotkey is available.
            // Immediately release our temporary registration.
            Win32.UnregisterHotKey(IntPtr.Zero, id);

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
            modifiers |= Win32.MOD_CONTROL;

        if (hotkey.Alt)
            modifiers |= Win32.MOD_ALT;

        if (hotkey.Shift)
            modifiers |= Win32.MOD_SHIFT;

        if (hotkey.Win)
            modifiers |= Win32.MOD_WIN;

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
