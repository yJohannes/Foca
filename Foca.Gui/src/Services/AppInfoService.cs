using Microsoft.UI.Xaml.Media;
using Microsoft.UI.Xaml.Media.Imaging;
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Text;
using System.Threading.Tasks;
using Windows.Storage;
using Windows.Storage.FileProperties;

using Foca.Core;
using Foca.Interop;

namespace Foca.Services;

/// <summary>
/// Resolves display info (app name, window title, icon) for a top-level window handle.
/// Call from the UI thread (it creates BitmapImage objects).
/// Requires the System.Drawing.Common NuGet package for icon extraction.
/// </summary>
public sealed class AppInfoService : IAppInfoService
{
    private static readonly Dictionary<string, ImageSource?> IconCache = new(StringComparer.OrdinalIgnoreCase);
    private static readonly Dictionary<string, string> NameCache = new(StringComparer.OrdinalIgnoreCase);

    public async Task<WindowAppInfo?> GetAsync(IntPtr hwnd)
    {
        if (hwnd == IntPtr.Zero || !Win32.IsWindow(hwnd)) return null;

        Win32.GetWindowThreadProcessId(hwnd, out uint pid);
        string? path = GetExePath(pid);
        if (path is null) return null;

        bool isAdmin = RunsAsAdministrator(pid);

        // UWP/packaged apps are hosted by ApplicationFrameHost; find the real process behind the window.
        if (Path.GetFileName(path).Equals("ApplicationFrameHost.exe", StringComparison.OrdinalIgnoreCase))
        {
            uint inner = FindHostedProcessId(hwnd, pid);
            if (inner != 0 && GetExePath(inner) is { } innerPath)
            {
                pid = inner;
                path = innerPath;
            }
        }

        string name = GetAppName(path);
        string title = GetTitle(hwnd);
        ImageSource? icon = await GetIconAsync(path);

        return new WindowAppInfo(hwnd, pid, path, name, title, icon, isAdmin);
    }

    // ---------- Name / title ----------

    private static string GetAppName(string path)
    {
        if (NameCache.TryGetValue(path, out var cached)) return cached;

        string name = "";
        try
        {
            var vi = FileVersionInfo.GetVersionInfo(path);
            name = FirstNonEmpty(vi.FileDescription, vi.ProductName);
        }
        catch { /* fall back to file name */ }

        if (string.IsNullOrWhiteSpace(name))
            name = Path.GetFileNameWithoutExtension(path);

        NameCache[path] = name;
        return name;
    }

    private static string FirstNonEmpty(params string?[] values)
        => values.FirstOrDefault(v => !string.IsNullOrWhiteSpace(v))?.Trim() ?? "";

    public string GetTitle(IntPtr hwnd)
    {
        int len = Win32.GetWindowTextLength(hwnd);
        if (len <= 0) return "";
        var sb = new StringBuilder(len + 1);
        Win32.GetWindowText(hwnd, sb, sb.Capacity);
        return sb.ToString();
    }

    // ---------- Icon ----------

    private static async Task<ImageSource?> GetIconAsync(string path)
    {
        if (IconCache.TryGetValue(path, out var cached)) return cached;

        ImageSource? result = await TryShellThumbnailAsync(path) ?? await TryAssociatedIconAsync(path);

        if (result is null)
            Log.Debug($"AppInfoService: no icon for {path}");

        IconCache[path] = result;
        return result;
    }

    /// <summary>The icon Explorer shows for the exe. No System.Drawing involved.</summary>
    private static async Task<ImageSource?> TryShellThumbnailAsync(string path)
    {
        try
        {
            var file = await StorageFile.GetFileFromPathAsync(path);
            using StorageItemThumbnail thumbnail = await file.GetThumbnailAsync(ThumbnailMode.SingleItem, 64);
            if (thumbnail is null || thumbnail.Size == 0) return null;

            var image = new BitmapImage();
            await image.SetSourceAsync(thumbnail);
            return image;
        }
        catch (Exception ex)
        {
            Log.Debug($"AppInfoService: thumbnail failed for {path}: {ex.Message}");
            return null;
        }
    }

    private static async Task<ImageSource?> TryAssociatedIconAsync(string path)
    {
        try
        {
            using var icon = System.Drawing.Icon.ExtractAssociatedIcon(path);
            if (icon is null) return null;

            using var bmp = icon.ToBitmap();
            using var ms = new MemoryStream();
            bmp.Save(ms, System.Drawing.Imaging.ImageFormat.Png);
            ms.Position = 0;

            var image = new BitmapImage { DecodePixelWidth = 48 };
            await image.SetSourceAsync(ms.AsRandomAccessStream());
            return image;
        }
        catch (Exception ex)
        {
            Log.Debug($"AppInfoService: associated icon failed for {path}: {ex.Message}");
            return null;
        }
    }

    // ---------- Process helpers ----------

    private static string? GetExePath(uint pid)
    {
        IntPtr h = Win32.OpenProcess(Win32.PROCESS_QUERY_LIMITED_INFORMATION, false, pid);
        if (h == IntPtr.Zero) return null;
        try
        {
            var sb = new StringBuilder(1024);
            int size = sb.Capacity;
            return Win32.QueryFullProcessImageName(h, 0, sb, ref size) ? sb.ToString() : null;
        }
        finally { Win32.CloseHandle(h); }
    }

    private static bool RunsAsAdministrator(uint pid)
    {
        IntPtr process = Win32.OpenProcess(Win32.PROCESS_QUERY_LIMITED_INFORMATION, false, pid);
        if (process == IntPtr.Zero) return false;
        try
        {
            if (!Win32.OpenProcessToken(process, Win32.TOKEN_QUERY, out IntPtr token)) return false;
            try
            {
                return Win32.GetTokenInformation(token, Win32.TokenElevation, out uint elevated, sizeof(uint), out _)
                    && elevated != 0;
            }
            finally { Win32.CloseHandle(token); }
        }
        finally { Win32.CloseHandle(process); }
    }

    private static uint FindHostedProcessId(IntPtr frameHost, uint hostPid)
    {
        uint found = 0;
        Win32.EnumChildWindows(frameHost, (child, _) =>
        {
            Win32.GetWindowThreadProcessId(child, out uint p);
            if (p != hostPid) { found = p; return false; }
            return true;
        }, IntPtr.Zero);
        return found;
    }
}
