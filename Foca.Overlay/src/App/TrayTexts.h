#pragma once

#include <string>


namespace Foca
{
    struct TrayTexts
    {
        std::wstring settings;
        std::wstring turn_off;
        std::wstring turn_on;
        std::wstring quit;
    };

    /// @param language The language setting: "en-US", "fi-FI" or "system". English if it isn't known.
    TrayTexts GetTrayTexts(const std::string& language);
}
