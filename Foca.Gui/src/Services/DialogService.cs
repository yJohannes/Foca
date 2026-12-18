using System;
using System.Threading.Tasks;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;
using Windows.Storage.Pickers;
using WinRT.Interop;
using WinUI3Localizer;

namespace Foca.Services;

/// <summary>Error messages and file pickers that belong to a window.</summary>
public sealed class DialogService
{
    private readonly Window _window;

    public DialogService(Window window) => _window = window;

    public async Task ShowErrorAsync(string title, string message)
    {
        var root = (FrameworkElement)_window.Content;

        var dialog = new ContentDialog
        {
            XamlRoot = root.XamlRoot,
            RequestedTheme = root.ActualTheme,
            Title = title,
            Content = message,
            CloseButtonText = Localizer.Get().GetLocalizedString("/MainWindow/ErrorDialogClose")
        };

        await dialog.ShowAsync();
    }

    /// <summary>Returns the chosen path, or null if the user cancelled.</summary>
    public async Task<string?> PickSaveFileAsync(string suggestedName, string typeName, string extension)
    {
        var picker = new FileSavePicker { SuggestedFileName = suggestedName };
        picker.FileTypeChoices.Add(typeName, new[] { extension });
        InitializeWithWindow.Initialize(picker, WindowNative.GetWindowHandle(_window));

        return (await picker.PickSaveFileAsync())?.Path;
    }

    /// <summary>Returns the chosen path, or null if the user cancelled.</summary>
    public async Task<string?> PickOpenFileAsync(string extension)
    {
        var picker = new FileOpenPicker();
        picker.FileTypeFilter.Add(extension);
        InitializeWithWindow.Initialize(picker, WindowNative.GetWindowHandle(_window));

        return (await picker.PickSingleFileAsync())?.Path;
    }
}
