using Microsoft.UI.Xaml.Media;
using Microsoft.UI.Xaml.Media.Imaging;
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading.Tasks;
using Windows.Storage;
using Windows.Storage.FileProperties;

namespace Foca.Services;

public sealed record WindowAppInfo(
    IntPtr Hwnd,
    uint ProcessId,
    string ExePath,
    string AppName,
    string WindowTitle,
    ImageSource? Icon);

/// <summary>
/// Resolves display info (app name, window title, icon) for a top-level window handle.
/// Call from the UI thread (it creates BitmapImage objects).
/// Requires the System.Drawing.Common NuGet package for icon extraction.
/// </summary>
public static class AppInfoService
{
    private static readonly Dictionary<string, ImageSource?> IconCache = new(StringComparer.OrdinalIgnoreCase);
    private static readonly Dictionary<string, string> NameCache = new(StringComparer.OrdinalIgnoreCase);

    public static async Task<WindowAppInfo?> GetAsync(IntPtr hwnd)
    {
        if (hwnd == IntPtr.Zero || !IsWindow(hwnd)) return null;

        GetWindowThreadProcessId(hwnd, out uint pid);
        string? path = GetExePath(pid);
        if (path is null) return null;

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

        return new WindowAppInfo(hwnd, pid, path, name, title, icon);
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

    private static string GetTitle(IntPtr hwnd)
    {
        int len = GetWindowTextLength(hwnd);
        if (len <= 0) return "";
        var sb = new StringBuilder(len + 1);
        GetWindowText(hwnd, sb, sb.Capacity);
        return sb.ToString();
    }

    // ---------- Icon ----------

    private static async Task<ImageSource?> GetIconAsync(string path)
    {
        if (IconCache.TryGetValue(path, out var cached)) return cached;

        ImageSource? result = await TryShellThumbnailAsync(path) ?? await TryAssociatedIconAsync(path);

        if (result is null)
            Debug.WriteLine($"AppInfoService: no icon for {path}");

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
            Debug.WriteLine($"AppInfoService: thumbnail failed for {path}: {ex.Message}");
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
            Debug.WriteLine($"AppInfoService: associated icon failed for {path}: {ex.Message}");
            return null;
        }
    }

    // ---------- Process helpers ----------

    private static string? GetExePath(uint pid)
    {
        IntPtr h = OpenProcess(0x1000 /* PROCESS_QUERY_LIMITED_INFORMATION */, false, pid);
        if (h == IntPtr.Zero) return null;
        try
        {
            var sb = new StringBuilder(1024);
            int size = sb.Capacity;
            return QueryFullProcessImageName(h, 0, sb, ref size) ? sb.ToString() : null;
        }
        finally { CloseHandle(h); }
    }

    private static uint FindHostedProcessId(IntPtr frameHost, uint hostPid)
    {
        uint found = 0;
        EnumChildWindows(frameHost, (child, _) =>
        {
            GetWindowThreadProcessId(child, out uint p);
            if (p != hostPid) { found = p; return false; }
            return true;
        }, IntPtr.Zero);
        return found;
    }

    // ---------- P/Invoke ----------

    private delegate bool EnumWindowsProc(IntPtr hWnd, IntPtr lParam);

    [DllImport("user32.dll")] private static extern bool IsWindow(IntPtr hWnd);
    [DllImport("user32.dll")] private static extern uint GetWindowThreadProcessId(IntPtr hWnd, out uint pid);
    [DllImport("user32.dll")] private static extern int GetWindowTextLength(IntPtr hWnd);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    private static extern int GetWindowText(IntPtr hWnd, StringBuilder text, int maxCount);
    [DllImport("user32.dll")]
    private static extern bool EnumChildWindows(IntPtr parent, EnumWindowsProc cb, IntPtr lParam);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern IntPtr OpenProcess(uint access, bool inherit, uint pid);
    [DllImport("kernel32.dll")] private static extern bool CloseHandle(IntPtr handle);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    private static extern bool QueryFullProcessImageName(IntPtr process, int flags, StringBuilder exeName, ref int size);
}