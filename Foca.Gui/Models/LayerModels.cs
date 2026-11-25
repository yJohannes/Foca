using Microsoft.UI.Xaml.Media;
using System;
using System.Collections.Generic;
using System.Collections.ObjectModel;
using System.Collections.Specialized;
using System.ComponentModel;
using System.Runtime.CompilerServices;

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

/// <summary>One window shown as a chip inside a layer.</summary>
public sealed class WindowItem : ObservableBase
{
    public IntPtr Hwnd { get; set; }
    public string AppName { get; set; } = "";
    public string Title { get; set; } = "";

    private ImageSource? _icon;
    public ImageSource? Icon { get => _icon; set => Set(ref _icon, value); }
}

/// <summary>A layer: one or more windows that are shown together above the overlay.</summary>
public sealed class LayerItem : ObservableBase
{
    public LayerItem()
    {
        Windows.CollectionChanged += OnWindowsChanged;
    }

    /// <summary>Identifier from your layering system (type is up to you).</summary>
    public object? LayerId { get; set; }

    public ObservableCollection<WindowItem> Windows { get; } = new();

    private int _number;
    public int Number { get => _number; set => Set(ref _number, value); }

    public int WindowCount => Windows.Count;
    public bool CanSplit => Windows.Count > 1;

    private bool _isFocused;
    public bool IsFocused { get => _isFocused; set => Set(ref _isFocused, value); }

    private bool _isDropTarget;
    public bool IsDropTarget { get => _isDropTarget; set => Set(ref _isDropTarget, value); }

    private void OnWindowsChanged(object? sender, NotifyCollectionChangedEventArgs e)
    {
        Raise(nameof(WindowCount));
        Raise(nameof(CanSplit));
    }
}