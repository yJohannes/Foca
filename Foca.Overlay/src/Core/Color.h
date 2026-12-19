#pragma once

#include <Windows.h>

#include <optional>
#include <string_view>


namespace Foca::Core
{
    /// Returns nullopt for anything but #RRGGBB.
    std::optional<COLORREF> ParseHexColor(std::string_view hex);
}