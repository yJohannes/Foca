using System.Threading.Tasks;

namespace Foca.Services;

/// <summary>Messages, questions and file pickers.</summary>
public interface IDialogService
{
    Task ShowErrorAsync(string title, string message);

    /// <summary>Returns true only if the user chose the button with <paramref name="confirmText"/>.</summary>
    Task<bool> ConfirmAsync(string title, string message, string confirmText);

    /// <summary>Returns the chosen path, or null if the user cancelled.</summary>
    Task<string?> PickSaveFileAsync(string suggestedName, string typeName, string extension);

    /// <summary>Returns the chosen path, or null if the user cancelled.</summary>
    Task<string?> PickOpenFileAsync(string extension);
}
