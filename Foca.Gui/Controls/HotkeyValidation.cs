using Foca.Controls;
using Windows.System;

namespace YourApp.Controls;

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
    AlreadyRegistered
}

public static class HotkeyValidation
{
    public static HotkeyValidationResult Validate(
        Hotkey hotkey,
        bool allowSingleKey = false)
    {
        // Ignore modifier-only presses.
        if (IsModifierKey(hotkey.Key))
            return HotkeyValidationResult.ModifierOnly;

        bool hasModifier =
            hotkey.Ctrl ||
            hotkey.Alt ||
            hotkey.Shift ||
            hotkey.Win;

        // Require at least one modifier unless configured otherwise.
        if (!allowSingleKey && !hasModifier)
            return HotkeyValidationResult.MissingModifier;

        // Secure Attention Sequence.
        if (IsReserved(hotkey))
            return HotkeyValidationResult.Reserved;

        // Ask Windows if someone already owns it.
        if (!GlobalHotkeyService.IsAvailable(hotkey))
            return HotkeyValidationResult.AlreadyRegistered;

        return HotkeyValidationResult.Valid;
    }

    public static string GetErrorMessage(HotkeyValidationResult result)
    {
        return result switch
        {
            HotkeyValidationResult.ModifierOnly =>
                "Press a non-modifier key.",

            HotkeyValidationResult.MissingModifier =>
                "Hotkeys must contain a modifier key.",

            HotkeyValidationResult.Reserved =>
                "This shortcut is reserved by Windows.",

            HotkeyValidationResult.AlreadyRegistered =>
                "That shortcut is already used by another application.",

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

    /// <summary>
    /// Checks for shortcuts Windows never allows applications to own.
    /// Keep this list intentionally very small.
    /// </summary>
    public static bool IsReserved(Hotkey hotkey)
    {
        // Ctrl+Alt+Del (Secure Attention Sequence)
        return hotkey.Ctrl &&
               hotkey.Alt &&
               hotkey.Key == VirtualKey.Delete;
    }
}