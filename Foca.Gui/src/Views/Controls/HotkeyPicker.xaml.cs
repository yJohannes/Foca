using Microsoft.UI.Input;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Input;
using Microsoft.UI.Xaml.Media;
using System;
using System.Threading.Tasks;
using Windows.System;
using Windows.UI.Core;
using WinUI3Localizer;

using Foca.Interop;
using Foca.Settings;

namespace Foca.Views.Controls;

public sealed partial class HotkeyPicker : UserControl
{
    public static readonly DependencyProperty HotkeyProperty = DependencyProperty.Register(
        nameof(Hotkey),
        typeof(Hotkey),
        typeof(HotkeyPicker),
        new PropertyMetadata(null, (picker, _) => ((HotkeyPicker)picker).OnHotkeyChanged()));

    public HotkeyPicker()
    {
        InitializeComponent();
        Loaded += HotkeyPicker_Loaded;
        Unloaded += HotkeyPicker_Unloaded;
    }

    public bool AllowSingleKey { get; set; } = false;

    /// <summary>Changes when the user has picked a hotkey and released it, or cleared it.</summary>
    public Hotkey? Hotkey
    {
        get => (Hotkey?)GetValue(HotkeyProperty);
        set => SetValue(HotkeyProperty, value);
    }

    /// <summary>Raised when the picker starts listening. Always followed by <see cref="CaptureEnded"/>.</summary>
    public event EventHandler? CaptureStarted;

    /// <summary>
    /// Raised once the picker has stopped listening and the pressed key is released,
    /// so global hotkeys can be registered again without firing right away.
    /// </summary>
    public event EventHandler? CaptureEnded;

    /// <summary>Returns true if the hotkey already belongs to another action in the app.</summary>
    public Func<Hotkey, bool>? IsUsedElsewhere { get; set; }

    private bool _listening;

    // The hotkey the user just pressed, until the key is released and it becomes the Hotkey.
    private Hotkey? _picked;

    // Root element we attached the click-outside handler to, so we can detach it later.
    private UIElement? _rootElement;

    // Cached so the error message can be re-translated when the language changes.
    // Valid = no error is being shown.
    private HotkeyValidationResult _lastValidation = HotkeyValidationResult.Valid;

    private void HotkeyPicker_Loaded(object sender, RoutedEventArgs e)
    {
        Localizer.Get().LanguageChanged -= Localizer_LanguageChanged; // Loaded can be raised more than once
        Localizer.Get().LanguageChanged += Localizer_LanguageChanged;
        RefreshText();
    }

    private void HotkeyPicker_Unloaded(object sender, RoutedEventArgs e)
    {
        // While a page opens, WinUI can raise a late Unloaded for a control that is already back.
        if (IsLoaded)
            return;

        // Don't leak the handlers.
        Localizer.Get().LanguageChanged -= Localizer_LanguageChanged;
        StopListening();
    }

    private void Localizer_LanguageChanged(object? sender, LanguageChangedEventArgs e)
        => DispatcherQueue.TryEnqueue(RefreshText);

    private void OnHotkeyChanged()
    {
        ClearValidation();
        UpdateText();
    }

    /// <summary>Reloads every text this control sets from code.</summary>
    private void RefreshText()
    {
        UpdateText();

        if (_lastValidation != HotkeyValidationResult.Valid)
            ValidationBar.Message = HotkeyValidation.GetErrorMessage(_lastValidation);
    }

    private void StartListening()
    {
        if (!_listening)
        {
            _listening = true;
            CaptureStarted?.Invoke(this, EventArgs.Empty);
        }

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

    /// <summary>Stops listening without changing the hotkey.</summary>
    public void CancelCapture()
    {
        StopListening();
        UpdateText();
    }

    /// <param name="pressedKey">The key that ended the capture, if any. It is still held down.</param>
    /// <param name="picked">The new hotkey, if the user picked one.</param>
    private void StopListening(VirtualKey pressedKey = VirtualKey.None, Hotkey? picked = null)
    {
        DetachRootHandler();

        if (!_listening)
            return;

        _listening = false;
        _picked = picked;
        _ = EndCaptureAsync(pressedKey, picked);
    }

    private async Task EndCaptureAsync(VirtualKey pressedKey, Hotkey? picked)
    {
        // Bounded (5 s), in case the key looks stuck.
        for (int i = 0; i < 100 && pressedKey != VirtualKey.None && Win32.IsKeyDown((int)pressedKey); i++)
            await Task.Delay(50);

        // Skipped if the user has already cleared the hotkey or picked another one.
        if (picked is not null && ReferenceEquals(picked, _picked))
        {
            _picked = null;
            Hotkey = picked;
        }

        CaptureEnded?.Invoke(this, EventArgs.Empty);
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

    private void CaptureButton_KeyDown(object sender, KeyRoutedEventArgs e)
    {
        if (!_listening)
            return;

        e.Handled = true;

        // ESC cancels picking without changing the current hotkey.
        if (e.Key == VirtualKey.Escape)
        {
            StopListening(e.Key);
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

        var candidate = new Hotkey
        {
            Key = e.Key,
            Ctrl = ctrl,
            Shift = shift,
            Alt = alt,
            Win = win
        };

        var result = HotkeyValidation.Validate(
            candidate,
            AllowSingleKey);

        if (result == HotkeyValidationResult.Valid && IsUsedElsewhere?.Invoke(candidate) == true)
            result = HotkeyValidationResult.UsedElsewhere;

        switch (result)
        {
            case HotkeyValidationResult.ModifierOnly:
                // Keep listening so the user can press the actual key.
                return;

            case HotkeyValidationResult.Valid:
                ClearValidation();

                StopListening(e.Key, picked: candidate);

                UpdateText();
                return;

            default:
                StopListening(e.Key);

                ShowError(result);
                return;
        }
    }

    private void ClearButton_Click(object sender, RoutedEventArgs e)
    {
        StopListening();
        _picked = null;
        ClearValidation();

        Hotkey = null;
        UpdateText();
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
        var hotkey = _picked ?? Hotkey;

        if (_listening)
            DisplayText.Text = l.GetLocalizedString("/HotkeyPicker/DisplayTextListening");
        else
            DisplayText.Text = hotkey?.ToString() ?? l.GetLocalizedString("/HotkeyPicker/DisplayTextSetHotkey");

        ClearButton.Visibility = hotkey is null
            ? Visibility.Collapsed
            : Visibility.Visible;
    }
}
