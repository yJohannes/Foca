using System;
using System.Threading.Tasks;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;
using Windows.Storage.Pickers;
using WinRT.Interop;
using WinUI3Localizer;

namespace Foca.Services;

/// <summary>Shows the dialogs on top of a window.</summary>
public sealed class DialogService : IDialogService
{
    private readonly Window _window;

    public DialogService(Window window) => _window = window;

    public async Task ShowErrorAsync(string title, string message)
        => await CreateDialog(title, message, closeText: "/MainWindow/ErrorDialogClose").ShowAsync();

    public async Task<bool> ConfirmAsync(string title, string message, string confirmText)
    {
        var dialog = CreateDialog(title, message, closeText: "/MainWindow/DialogCancel");
        dialog.PrimaryButtonText = confirmText;
        dialog.DefaultButton = ContentDialogButton.Close; // so Enter alone changes nothing

        return await dialog.ShowAsync() == ContentDialogResult.Primary;
    }

    private ContentDialog CreateDialog(string title, string message, string closeText)
    {
        var root = (FrameworkElement)_window.Content;

        return new ContentDialog
        {
            XamlRoot = root.XamlRoot,
            RequestedTheme = root.ActualTheme,
            Title = title,
            Content = message,
            CloseButtonText = Localizer.Get().GetLocalizedString(closeText)
        };
    }

    public async Task<string?> PickSaveFileAsync(string suggestedName, string typeName, string extension)
    {
        var picker = new FileSavePicker { SuggestedFileName = suggestedName };
        picker.FileTypeChoices.Add(typeName, new[] { extension });
        InitializeWithWindow.Initialize(picker, WindowNative.GetWindowHandle(_window));

        return (await picker.PickSaveFileAsync())?.Path;
    }

    public async Task<string?> PickOpenFileAsync(string extension)
    {
        var picker = new FileOpenPicker();
        picker.FileTypeFilter.Add(extension);
        InitializeWithWindow.Initialize(picker, WindowNative.GetWindowHandle(_window));

        return (await picker.PickSingleFileAsync())?.Path;
    }
}
