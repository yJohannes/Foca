#pragma once

#include <optional>

#include "Windowing/Core/Types.h"


namespace Foca::Windowing::Platform
{
    class WindowPlatform
    {
    public:
        virtual ~WindowPlatform() = default;

        virtual void SetZOrder(
            WindowId window,
            std::optional<WindowId> insertAfter) = 0;

        virtual void Show(WindowId window) = 0;
        virtual void Hide(WindowId window) = 0;
    };
}