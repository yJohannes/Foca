using Microsoft.UI.Input;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Input;
using Microsoft.UI.Xaml.Media;
using System;
using Windows.System;
using Windows.UI.Core;
using WinUI3Localizer;

namespace Foca.Views.Controls;

public sealed partial class HotkeyPicker : UserControl
{
    public HotkeyPicker()
    {
        InitializeComponent();
        Loaded += (_, _) => RefreshText();
        Unloaded += (_, _) => StopListening(); // don't leak the root handler
    }

    public bool AllowSingleKey { get; set; } = false;

    public Hotkey? Hotkey { get; private set; }

    public event EventHandler<Hotkey?>? HotkeyChanged;

    private bool _listening;

    // Root element we attached the click-outside handler to, so we can detach it later.
    private UIElement? _rootElement;

    // Cached so the error message can be re-translated when the language changes.
    // Valid = no error is being shown.
    private HotkeyValidationResult _lastValidation = HotkeyValidationResult.Valid;

    /// <summary>
    /// Reloads every piece of text this control sets from code. Call it after the app language changes.
    /// </summary>
    public void RefreshText()
    {
        UpdateText();

        if (_lastValidation != HotkeyValidationResult.Valid)
            ValidationBar.Message = HotkeyValidation.GetErrorMessage(_lastValidation);
    }

    private void StartListening()
    {
        _listening = true;

        // Avoid double subscription if the button is clicked while already listening.
        DetachRootHandler();

        if (XamlRoot?.Content is UIElement root)
        {
            _rootElement = root;

            // handledEventsToo: buttons and other controls mark pointer events as handled,
            // and we still want to know about those clicks.
            root.AddHandler(
                UIElement.PointerPressedEvent,
                new PointerEventHandler(Root_PointerPressed),
                handledEventsToo: true);
        }
    }

    private void StopListening()
    {
        _listening = false;
        DetachRootHandler();
    }

    private void DetachRootHandler()
    {
        _rootElement?.RemoveHandler(
            UIElement.PointerPressedEvent,
            new PointerEventHandler(Root_PointerPressed));

        _rootElement = null;
    }

    private void Root_PointerPressed(object sender, PointerRoutedEventArgs e)
    {
        if (!_listening)
            return;

        // Clicking the capture button itself shouldn't cancel.
        if (e.OriginalSource is DependencyObject source && IsInside(source, CaptureButton))
            return;

        StopListening();
        UpdateText();
    }

    private static bool IsInside(DependencyObject? node, DependencyObject ancestor)
    {
        while (node is not null)
        {
            if (ReferenceEquals(node, ancestor))
                return true;

            node = VisualTreeHelper.GetParent(node);
        }

        return false;
    }

    private void CaptureButton_Click(object sender, RoutedEventArgs e)
    {
        ClearValidation();

        StartListening();
        UpdateText();

        CaptureButton.Focus(FocusState.Programmatic);
    }

    private void CaptureButton_LostFocus(object sender, RoutedEventArgs e)
    {
        if (_listening)
        {
            StopListening();
            UpdateText();
        }
    }

    /// <summary>Shows a hotkey. Doesn't raise <see cref="HotkeyChanged"/>, which is for user changes.</summary>
    public void SetHotkey(Hotkey? hk)
    {
        StopListening();
        ClearValidation();

        Hotkey = hk;

        UpdateText();
    }

    private void CaptureButton_KeyDown(object sender, KeyRoutedEventArgs e)
    {
        if (!_listening)
            return;

        e.Handled = true;

        // ESC cancels picking without changing the current hotkey.
        if (e.Key == VirtualKey.Escape)
        {
            StopListening();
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
                StopListening();

                UpdateText();

                HotkeyChanged?.Invoke(this, Hotkey);
                return;

            default:
                StopListening();

                ShowError(result);
                return;
        }
    }

    private void ClearButton_Click(object sender, RoutedEventArgs e)
    {
        SetHotkey(null);
        HotkeyChanged?.Invoke(this, null);
    }

    private void ShowError(HotkeyValidationResult result)
    {
        _lastValidation = result;

        ValidationBar.Message = HotkeyValidation.GetErrorMessage(result);
        ValidationBar.IsOpen = true;

        UpdateText(); // Keeps showing the previous valid hotkey
    }

    private void ClearValidation()
    {
        _lastValidation = HotkeyValidationResult.Valid;
        ValidationBar.IsOpen = false;
    }

    private void UpdateText()
    {
        var l = Localizer.Get();

        if (_listening)
            DisplayText.Text = l.GetLocalizedString("/HotkeyPicker/DisplayTextListening");
        else
            DisplayText.Text = Hotkey?.ToString() ?? l.GetLocalizedString("/HotkeyPicker/DisplayTextSetHotkey");

        ClearButton.Visibility = Hotkey is null
            ? Visibility.Collapsed
            : Visibility.Visible;
    }
}
