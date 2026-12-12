#include "pch.h"
#include "Color.h"

#include "Log.h"


namespace Foca::Core
{
    COLORREF ParseHexColor(std::string_view hex)
    {
        if (hex.size() != 7 || hex[0] != '#')
        {
            FOCA_LOG_ERROR("Invalid color format: '{}'. Expected format is '#RRGGBB'.", hex);
            throw std::invalid_argument("Invalid color format.");
        }

        auto parse = [](std::string_view s)
        {
            return static_cast<BYTE>(std::stoul(std::string(s), nullptr, 16));
        };

        BYTE r = parse(hex.substr(1, 2));
        BYTE g = parse(hex.substr(3, 2));
        BYTE b = parse(hex.substr(5, 2));

        return RGB(r, g, b);
    }
}