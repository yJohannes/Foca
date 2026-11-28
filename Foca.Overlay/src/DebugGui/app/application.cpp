#include "pch.h"

#include "application.h"

#include <cstdlib>
#include <stop_token>

#include <imgui/imgui.h>

#include "DebugGUI/platform/window.h"


namespace Foca::Debug
{
    Application::Application(Window& window)
        : window_(window)
    {
    }

    int Application::Run(std::stop_token stop_token)
    {
        while (!stop_token.stop_requested() && !window_.ShouldClose())
        {
            window_.PollEvents();
            window_.BeginFrame();

            ImGui::DockSpaceOverViewport();
            main_view_.Render();

            window_.EndFrame();
        }

        return EXIT_SUCCESS;
    }
}
