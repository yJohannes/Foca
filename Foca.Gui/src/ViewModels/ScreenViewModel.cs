using System;
using CommunityToolkit.Mvvm.ComponentModel;

namespace Foca.ViewModels;

/// <summary>A screen in the list where the user chooses which ones to dim.</summary>
public sealed partial class ScreenViewModel : ObservableObject
{
    private readonly Action<bool> _onIsDimmedChanged;

    [ObservableProperty]
    private bool _isDimmed;

    public ScreenViewModel(string name, string details, bool isDimmed, Action<bool> onIsDimmedChanged)
    {
        Name = name;
        Details = details;
        _isDimmed = isDimmed;
        _onIsDimmedChanged = onIsDimmedChanged;
    }

    public string Name { get; }
    public string Details { get; }

    partial void OnIsDimmedChanged(bool value) => _onIsDimmedChanged(value);
}
