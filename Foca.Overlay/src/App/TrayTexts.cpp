#include "pch.h"
#include "TrayTexts.h"

#include <vector>


namespace Foca
{
    namespace
    {
        /// The first of the user's Windows languages that Foca has, like AppLanguage.cs in the
        /// settings app.
        bool WindowsPrefersFinnish()
        {
            ULONG count = 0;
            ULONG size = 0;

            if (!::GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &count, nullptr, &size))
                return false;

            std::vector<wchar_t> names(size); // each ends with a null, and the list with another one

            if (!::GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &count, names.data(), &size))
                return false;

            for (const wchar_t* name = names.data(); *name; name += std::wcslen(name) + 1)
            {
                const std::wstring language = std::wstring(name).substr(0, 2);

                if (language == L"fi" || language == L"en")
                    return language == L"fi";
            }

            return false;
        }
    }

    TrayTexts GetTrayTexts(const std::string& language)
    {
        if (language == "fi-FI" || (language == "system" && WindowsPrefersFinnish()))
            return { L"Asetukset", L"Laita himmennys pois", L"Laita himmennys päälle", L"Sulje Foca" };

        return { L"Settings", L"Turn dimming off", L"Turn dimming on", L"Quit Foca" };
    }
}
