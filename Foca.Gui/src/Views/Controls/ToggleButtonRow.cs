using System;
using System.Collections.Generic;
using System.Linq;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Controls.Primitives;

namespace Foca.Views.Controls;

/// <summary>
/// A row of joined toggle buttons where exactly one is selected.
/// Add <see cref="ToggleButton"/>s as children and give each a string Tag, which is its value.
/// </summary>
public sealed partial class ToggleButtonRow : StackPanel
{
    private const double OuterCornerRadius = 8;

    public static readonly DependencyProperty SelectedValueProperty = DependencyProperty.Register(
        nameof(SelectedValue),
        typeof(string),
        typeof(ToggleButtonRow),
        new PropertyMetadata(null, (row, _) => ((ToggleButtonRow)row).ShowSelection()));

    private bool _isPrepared;

    public ToggleButtonRow()
    {
        Orientation = Orientation.Horizontal;
        Loaded += (_, _) => PrepareButtons();
    }

    /// <summary>The Tag of the selected button.</summary>
    public string? SelectedValue
    {
        get => (string?)GetValue(SelectedValueProperty);
        set => SetValue(SelectedValueProperty, value);
    }

    /// <summary>Raised when the user selects another button, not when code sets <see cref="SelectedValue"/>.</summary>
    public event EventHandler<string>? SelectionChanged;

    private IEnumerable<ToggleButton> Buttons => Children.OfType<ToggleButton>();

    private void PrepareButtons()
    {
        // Loaded can be raised more than once.
        if (_isPrepared)
            return;

        _isPrepared = true;

        var buttons = Buttons.ToList();

        for (int i = 0; i < buttons.Count; i++)
        {
            double left = i == 0 ? OuterCornerRadius : 0;
            double right = i == buttons.Count - 1 ? OuterCornerRadius : 0;

            buttons[i].CornerRadius = new CornerRadius(left, right, right, left);
            buttons[i].Margin = new Thickness(i == 0 ? 0 : -1, 0, 0, 0); // neighbours share a border
            buttons[i].Click += Button_Click;
        }

        ShowSelection();
    }

    private void Button_Click(object sender, RoutedEventArgs e)
    {
        string? value = ((ToggleButton)sender).Tag as string;

        if (value is null || value == SelectedValue)
        {
            ShowSelection(); // the click switched the selected button off
            return;
        }

        SelectedValue = value;
        SelectionChanged?.Invoke(this, value);
    }

    private void ShowSelection()
    {
        foreach (var button in Buttons)
            button.IsChecked = button.Tag as string == SelectedValue;
    }
}
