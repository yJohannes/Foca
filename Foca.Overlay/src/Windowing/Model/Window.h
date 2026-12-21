#pragma once

#include <optional>

#include "Types.h"


namespace Foca::Windowing
{
	struct Window
	{
		WindowId id;
		std::optional<LayerId> layer_id;
	};

}

