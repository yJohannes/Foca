#include "pch.h"

#include "SystemTheme.h"

namespace Foca::Theme::SystemTheme
{
    bool PrefersDarkMode()
    {
        HKEY hKey;
        if (::RegOpenKeyExW(HKEY_CURRENT_USER,
                L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                0, KEY_READ, &hKey) != ERROR_SUCCESS)
        {
            return true; // sensible default if the key is missing
        }

        DWORD value = 1;
        DWORD size  = sizeof(value);
        ::RegQueryValueExW(hKey, L"AppsUseLightTheme", nullptr, nullptr,
                          reinterpret_cast<LPBYTE>(&value), &size);
        ::RegCloseKey(hKey);

        return value == 0; // 0 = dark, 1 = light
    }
}
