using System;
using System.Collections.Generic;
using System.Collections.ObjectModel;
using System.Collections.Specialized;
using System.ComponentModel;
using System.Runtime.CompilerServices;
using Microsoft.UI.Xaml.Media;

namespace Foca.Models;

public abstract class ObservableBase : INotifyPropertyChanged
{
    public event PropertyChangedEventHandler? PropertyChanged;

    protected void Set<T>(ref T field, T value, [CallerMemberName] string? name = null)
    {
        if (EqualityComparer<T>.Default.Equals(field, value)) return;
        field = value;
        PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(name));
    }

    protected void Raise([CallerMemberName] string? name = null)
        => PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(name));
}

/// <summary>One window shown as a card (in the pool or inside a layer).</summary>
public sealed class WindowItem : ObservableBase
{
    public IntPtr Hwnd { get; set; }
    public string AppName { get; set; } = "";

    private string _title = "";
    public string Title { get => _title; set => Set(ref _title, value); }

    private ImageSource? _icon;
    public ImageSource? Icon
    {
        get => _icon;
        set
        {
            Set(ref _icon, value);
            Raise(nameof(HasIcon));
            Raise(nameof(NoIcon));
        }
    }

    public bool HasIcon => _icon != null;
    public bool NoIcon => _icon == null;

    private bool _isFocused;
    public bool IsFocused { get => _isFocused; set => Set(ref _isFocused, value); }
}

/// <summary>A layer the user sees as a card: windows shown together above the overlay.</summary>
public sealed class LayerItem : ObservableBase
{
    public LayerItem()
    {
        Windows.CollectionChanged += OnWindowsChanged;
    }

    /// <summary>Layer id as assigned by the overlay.</summary>
    public uint LayerId { get; set; }

    public ObservableCollection<WindowItem> Windows { get; } = new();

    private int _number;
    public int Number { get => _number; set => Set(ref _number, value); }

    public int WindowCount => Windows.Count;

    private bool _isHovered;
    public bool IsHovered { get => _isHovered; set => Set(ref _isHovered, value); }

    private bool _isDropTarget;
    public bool IsDropTarget { get => _isDropTarget; set => Set(ref _isDropTarget, value); }

    private void OnWindowsChanged(object? sender, NotifyCollectionChangedEventArgs e)
        => Raise(nameof(WindowCount));
}
