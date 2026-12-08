using System.Runtime.InteropServices;
using System.Text;

namespace Foca.Helpers
{
    internal static class RuntimeHelper
    {
        [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
        private static extern int GetCurrentPackageFullName(ref int length, StringBuilder? name);

        public static bool IsPackaged
        {
            get
            {
                int length = 0;
                return GetCurrentPackageFullName(ref length, null) != 15700; // APPMODEL_ERROR_NO_PACKAGE
            }
        }
    }
}
