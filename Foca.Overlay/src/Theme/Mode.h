#pragma once

#include <cstdint>

#include "SystemTheme.h"


namespace Foca::Theme
{
	enum class Mode : std::uint8_t
	{
		Light  = 0,
		Dark   = 1,
		System = 2
	};

	constexpr bool IsDark(Mode theme)
	{
		return theme == Foca::Theme::Mode::Dark
			|| (theme == Foca::Theme::Mode::System
				&& Foca::Theme::SystemTheme::PrefersDarkMode());
	}
}