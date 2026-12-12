#pragma once

#include <cstdint>


namespace Foca::Backdrop
{
    enum class Material : std::uint8_t
    {
        DwmBlur = 0,
        Acrylic = 1,
        Opaque = 2
    };
}