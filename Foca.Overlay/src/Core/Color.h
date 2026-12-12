#pragma once

#include <Windows.h>

#include <string_view>


namespace Foca::Core
{
    COLORREF ParseHexColor(std::string_view hex);

}