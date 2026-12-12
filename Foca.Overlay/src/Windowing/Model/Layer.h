#pragma once

#include "Window.h"


namespace Foca::Windowing
{
	class Layer
	{
		void AddWindow(const Window& window);
		void RemoveWindow(const Window& window);
	};
}

