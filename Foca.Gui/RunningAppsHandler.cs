//using Foca.Helpers;
//using Microsoft.UI.Xaml.Media.Imaging;
//using System;
//using System.Collections.Generic;
//using System.Diagnostics;
//using System.Linq;
//using System.Text;
//using System.Threading.Tasks;

//public class WindowProcessInfo
//{
//    public IntPtr Handle { get; set; }
//    public uint ProcessId { get; set; }
//    public string Title { get; set; }
//}

//public class AppInfo
//{
//    public string ProcessName { get; set; }
//    public string Title { get; set; }
//    public BitmapImage Icon { get; set; }
//}


//namespace Foca
//{
//    internal class RunningAppsHandler
//    {
//        public static List<WindowProcessInfo> GetVisibleWindows()
//        {
//            var result = new List<WindowProcessInfo>();

//            Win32.EnumWindows((hWnd, lParam) =>
//            {
//                if (!Win32.IsWindowVisible(hWnd))
//                    return true;

//                int length = Win32.GetWindowTextLength(hWnd);
//                if (length == 0)
//                    return true; // skip windows with no title

//                var sb = new StringBuilder(length + 1);
//                Win32.GetWindowText(hWnd, sb, sb.Capacity);

//                Win32.GetWindowThreadProcessId(hWnd, out uint pid);

//                result.Add(new WindowProcessInfo
//                {
//                    Handle = hWnd,
//                    ProcessId = pid,
//                    Title = sb.ToString()
//                });

//                return true;
//            }, IntPtr.Zero);

//            return result;
//        }


//        public static List<AppInfo> GetRunningApps()
//        {
//            var windows = GetVisibleWindows();
//            var apps = new List<AppInfo>();

//            foreach (var win in windows)
//            {
//                try
//                {
//                    var process = Process.GetProcessById((int)win.ProcessId);

//                    var path = process.MainModule?.FileName;
//                    if (string.IsNullOrEmpty(path))
//                        continue;

//                    var icon = GetIcon(path);
//                    var image = IconToBitmapImage(icon);

//                    apps.Add(new AppInfo
//                    {
//                        ProcessName = process.ProcessName,
//                        Title = win.Title,
//                        Icon = image
//                    });
//                }
//                catch
//                {
//                    // skip inaccessible/system processes
//                }
//            }

//            return apps;
//        }

//        private static bool IsToolWindow(IntPtr hWnd)
//        {
//            return (Win32.GetWindowLong(hWnd, Win32.GWL_EXSTYLE) & Win32.WS_EX_TOOLWINDOW) != 0;
//        }

//        private static Icon GetIcon(string filePath)
//        {
//            try
//            {
//                return Icon.ExtractAssociatedIcon(filePath);
//            }
//            catch
//            {
//                return SystemIcons.Application; // fallback
//            }
//        }
//    }
//}
