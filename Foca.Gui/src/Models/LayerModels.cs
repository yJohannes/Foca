using System;
using System.Collections.ObjectModel;
using CommunityToolkit.Mvvm.ComponentModel;

namespace Foca.Models;

/// <summary>One window shown as a card (in the pool or inside a layer).</summary>
public sealed partial class WindowItem : ObservableObject
{
    public IntPtr Hwnd { get; set; }

    public string AppName { get; set; } = "";

    [ObservableProperty]
    private string _title = "";

    /// <summary>An ImageSource. Typed as object so this class doesn't depend on the UI.</summary>
    public object? Icon { get; set; }

    public bool HasIcon => Icon is not null;

    public bool NoIcon => Icon is null;

    /// <summary>Its app runs as administrator, so the overlay can't move it, and it can't be in a layer.</summary>
    public bool IsAdmin { get; set; }

    [ObservableProperty]
    private bool _isFocused;
}

/// <summary>A layer the user sees as a card: windows shown together above the overlay.</summary>
public sealed partial class LayerItem : ObservableObject
{
    public LayerItem()
    {
        Windows.CollectionChanged += (_, _) => OnPropertyChanged(nameof(WindowCount));
    }

    /// <summary>Layer id as assigned by the overlay.</summary>
    public uint LayerId { get; set; }

    public ObservableCollection<WindowItem> Windows { get; } = [];

    public int WindowCount => Windows.Count;

    /// <summary>Position on the page, starting from 1.</summary>
    [ObservableProperty]
    private int _number;

    [ObservableProperty]
    private bool _isHovered;

    [ObservableProperty]
    private bool _isDropTarget;
}
