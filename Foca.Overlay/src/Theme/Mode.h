#pragma once

#include <cstdint>


namespace Foca::Theme
{
	enum class Mode : std::uint8_t
	{
		Light  = 0,
		Dark   = 1,
		System = 2
	};
}