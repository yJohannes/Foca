using System.Threading.Tasks;

namespace Foca.Services;

/// <summary>Error messages and file pickers.</summary>
public interface IDialogService
{
    Task ShowErrorAsync(string title, string message);

    /// <summary>Returns the chosen path, or null if the user cancelled.</summary>
    Task<string?> PickSaveFileAsync(string suggestedName, string typeName, string extension);

    /// <summary>Returns the chosen path, or null if the user cancelled.</summary>
    Task<string?> PickOpenFileAsync(string extension);
}
