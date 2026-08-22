using Microsoft.UI.Input;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Input;
using System;
using Windows.System;
using Windows.UI.Core;


// To learn more about WinUI, the WinUI project structure,
// and more about our project templates, see: http://aka.ms/winui-project-info.

namespace Foca.Controls;

public sealed partial class HotkeyPicker : UserControl
{
    public HotkeyPicker()
    {
        InitializeComponent();
        UpdateText();
    }

    public bool AllowSingleKey { get; set; } = false;

    public string InvalidHotkeyText { get; set; } =
        "Hotkey must include at least one modifier key.";

    public string PlaceholderText { get; set; } =
        "Set Hotkey";
    public Hotkey? Hotkey { get; private set; }

    public event EventHandler<Hotkey>? HotkeyChanged;

    private bool _listening;

    private void CaptureButton_Click(object sender, RoutedEventArgs e)
    {
        ClearValidation();

        _listening = true;

        DisplayText.Text = "Listening... (Esc)";
        CaptureButton.Focus(FocusState.Programmatic);
    }

    private void CaptureButton_LostFocus(object sender, RoutedEventArgs e)
    {
        if (_listening)
        {
            _listening = false;
            UpdateText();
        }
    }

    public void SetHotkey(Hotkey hk)
    {
        ArgumentNullException.ThrowIfNull(hk);

        _listening = false;
        ClearValidation();

        Hotkey = hk;

        UpdateText();

        HotkeyChanged?.Invoke(this, Hotkey);
    }

    private void CaptureButton_KeyDown(object sender, KeyRoutedEventArgs e)
    {
        if (!_listening)
            return;

        e.Handled = true;

        // ESC cancels picking without changing the current hotkey.
        if (e.Key == VirtualKey.Escape)
        {
            _listening = false;
            ClearValidation();
            UpdateText();
            return;
        }


        var state = InputKeyboardSource.GetKeyStateForCurrentThread;

        bool ctrl = state(VirtualKey.Control).HasFlag(CoreVirtualKeyStates.Down);
        bool shift = state(VirtualKey.Shift).HasFlag(CoreVirtualKeyStates.Down);
        bool alt = state(VirtualKey.Menu).HasFlag(CoreVirtualKeyStates.Down);
        bool win =
            state(VirtualKey.LeftWindows).HasFlag(CoreVirtualKeyStates.Down) ||
            state(VirtualKey.RightWindows).HasFlag(CoreVirtualKeyStates.Down);

        var candidate = new Hotkey(
            e.Key,
            ctrl,
            shift,
            alt,
            win);

        var result = HotkeyValidation.Validate(
            candidate,
            AllowSingleKey);

        switch (result)
        {
            case HotkeyValidationResult.ModifierOnly:
                // Keep listening so the user can press the actual key.
                return;

            case HotkeyValidationResult.Valid:
                ClearValidation();

                Hotkey = candidate;
                _listening = false;

                UpdateText();

                HotkeyChanged?.Invoke(this, Hotkey);
                return;

            default:
                _listening = false;

                ShowError(HotkeyValidation.GetErrorMessage(result));
                return;
        }
    }
    private void ShowError(string message)
    {
        ValidationBar.Message = message;
        ValidationBar.IsOpen = true;

        UpdateText(); // Keeps showing the previous valid hotkey
    }

    private void ClearValidation()
    {
        ValidationBar.IsOpen = false;
    }

    private void UpdateText()
    {
        DisplayText.Text = Hotkey?.ToString() ?? "Set Hotkey";
    }
}