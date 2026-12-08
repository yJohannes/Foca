using System.Runtime.InteropServices;

namespace Foca.Helpers;

internal static partial class Kernel32
{
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    [return: MarshalAs(UnmanagedType.Bool)]
    internal static extern bool WaitNamedPipe(
        string lpNamedPipeName,
        uint nTimeOut);
}