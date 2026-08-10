#pragma once

#include <optional>

#include "Core/Types.h"


namespace Foca::Windowing
{
	struct Window
	{
		WindowId id;
		std::optional<LayerId> layerId;
	};

}

