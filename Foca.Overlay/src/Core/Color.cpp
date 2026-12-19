#include "pch.h"
#include "Color.h"

#include <charconv>
#include <cstdint>


namespace Foca::Core
{
    std::optional<COLORREF> ParseHexColor(std::string_view hex)
    {
        if (hex.size() != 7 || hex[0] != '#')
            return std::nullopt;

        uint32_t rgb = 0;
        const char* const end = hex.data() + hex.size();
        const auto [parsed_end, error] = std::from_chars(hex.data() + 1, end, rgb, 16);

        if (error != std::errc{} || parsed_end != end)
            return std::nullopt;

        return RGB((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF);
    }
}