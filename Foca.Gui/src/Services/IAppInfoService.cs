using System;
using System.Threading.Tasks;

namespace Foca.Services;

/// <param name="Icon">An ImageSource, or null if the app has no icon.</param>
public sealed record WindowAppInfo(
    IntPtr Hwnd,
    uint ProcessId,
    string ExePath,
    string AppName,
    string WindowTitle,
    object? Icon);

/// <summary>Names, titles and icons of other apps' windows.</summary>
public interface IAppInfoService
{
    /// <summary>Returns null if the window is gone or its app can't be read.</summary>
    Task<WindowAppInfo?> GetAsync(IntPtr hwnd);

    /// <summary>Returns "" if the window has no title or is gone.</summary>
    string GetTitle(IntPtr hwnd);
}
