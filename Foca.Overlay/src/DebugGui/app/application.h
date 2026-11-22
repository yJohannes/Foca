#pragma once

#include "DebugGUI/platform/window.h"
#include "DebugGUI/ui/main_view.h"


namespace Foca::Debug
{
    class Application
    {
    public:
        Application(Window& window);
        int Run();

    private:
        Window& window_;
        MainView main_view_;
    };
}
