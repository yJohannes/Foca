using Foca.Interop;

namespace Foca.Helpers;

internal static class RuntimeHelper
{
    /// <summary>True when installed as a package, false when the exe is run directly.</summary>
    public static bool IsPackaged
    {
        get
        {
            int length = 0;
            return Win32.GetCurrentPackageFullName(ref length, null) != Win32.APPMODEL_ERROR_NO_PACKAGE;
        }
    }
}
