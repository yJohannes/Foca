#include "pch.h"

#include "application.h"

#include <cstdlib>

#include <imgui/imgui.h>

#include "DebugGUI/platform/window.h"


namespace Foca::Debug
{
    //namespace
    //{
    //    auto CreateGuiLogger()
    //    {
    //        log::Initialize(LogsDir() / "wce_gui.log");

    //        return log::CreateLogger(
    //            "gui",
    //            log::SinkPolicy::ConsoleAndFile);
    //    }

    //    auto CreateLogger(std::string_view name)
    //    {
    //        return log::CreateLogger(
    //            name,
    //            log::SinkPolicy::ConsoleAndFile);
    //    }
    //}

    Application::Application(Window& window)
        : window_(window)
        //, logger_(CreateGuiLogger())
    {
    }

    int Application::Run()
    {
        while (!window_.ShouldClose())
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
