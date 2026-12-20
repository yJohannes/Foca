using System;
using System.Collections.Generic;
using System.Linq;
using System.Runtime.InteropServices;
using System.Threading.Tasks;
using Windows.Devices.Display;

using Foca.Core;
using Foca.Models;

namespace Foca.Interop;

public static class Screens
{
    /// <summary>The connected screens, from left to right.</summary>
    public static async Task<IReadOnlyList<Screen>> GetAsync()
    {
        var monitors = new List<Win32.MONITORINFOEX>();

        Win32.EnumDisplayMonitors(IntPtr.Zero, IntPtr.Zero, (hMonitor, _, _, _) =>
        {
            var info = new Win32.MONITORINFOEX { Size = Marshal.SizeOf<Win32.MONITORINFOEX>() };

            // Fails if the screen was disconnected just now.
            if (Win32.GetMonitorInfo(hMonitor, ref info))
                monitors.Add(info);

            return true;
        }, IntPtr.Zero);

        var screens = new List<Screen>();

        foreach (var monitor in monitors.OrderBy(m => m.Monitor.Left).ThenBy(m => m.Monitor.Top))
        {
            string id = GetId(monitor.DeviceName);
            var (name, isBuiltIn) = await GetNameAsync(id);

            screens.Add(new Screen(
                id,
                name,
                isBuiltIn,
                IsMain: (monitor.Flags & Win32.MONITORINFOF_PRIMARY) != 0,
                Width: monitor.Monitor.Right - monitor.Monitor.Left,
                Height: monitor.Monitor.Bottom - monitor.Monitor.Top));
        }

        return screens;
    }

    /// <summary>Must be the same as GetScreenId() in the overlay's Win32WindowSystem.cpp.</summary>
    private static string GetId(string deviceName)
    {
        var screen = new Win32.DISPLAY_DEVICE { Size = Marshal.SizeOf<Win32.DISPLAY_DEVICE>() };

        for (uint i = 0; Win32.EnumDisplayDevices(deviceName, i, ref screen, Win32.EDD_GET_DEVICE_INTERFACE_NAME); i++)
        {
            if ((screen.StateFlags & Win32.DISPLAY_DEVICE_ACTIVE) != 0 && screen.DeviceId != "")
                return screen.DeviceId;
        }

        return deviceName;
    }

    private static async Task<(string? Name, bool IsBuiltIn)> GetNameAsync(string id)
    {
        try
        {
            var monitor = await DisplayMonitor.FromInterfaceIdAsync(id);

            return (
                string.IsNullOrWhiteSpace(monitor.DisplayName) ? null : monitor.DisplayName,
                monitor.ConnectionKind == DisplayMonitorConnectionKind.Internal);
        }
        catch (Exception ex)
        {
            // For example a virtual machine's screen, or one that was disconnected just now.
            Log.Error($"Couldn't get the name of the screen '{id}'.", ex);
            return (null, false);
        }
    }
}
