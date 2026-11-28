#include "pch.h"

#ifdef _DEBUG

#include "DebugWindowManager.h"

#include "Core/Log.h"
#include "DebugGUI/app/application.h"
#include "DebugGUI/platform/window.h"

namespace Foca::Debug
{
    WindowManager::~WindowManager()
    {
        Stop();
    }

    void WindowManager::Start()
    {
        if (thread_.joinable())
        {
            return;
        }

        running_ = true;
        thread_ = std::jthread([this](std::stop_token stop_token)
        {
            ThreadMain(stop_token);
        });
    }

    void WindowManager::Stop()
    {
        if (!thread_.joinable())
        {
            return;
        }

        thread_.request_stop();
        thread_.join();
    }

    void WindowManager::ThreadMain(std::stop_token stop_token)
    {
        try
        {
            // Created, used and destroyed on this thread (GLFW requirement).
            Window window;

            if (!window.Initialize())
            {
                FOCA_LOG_ERROR("Failed to create debug window.");
                running_ = false;
                return;
            }

            Application app(window);
            app.Run(stop_token);
        }
        catch (const std::exception& e)
        {
            FOCA_LOG_ERROR("Debug window thread crashed: {}", e.what());
        }
        catch (...)
        {
            FOCA_LOG_ERROR("Debug window thread crashed (unknown exception).");
        }

        running_ = false;
    }
}

#endif // _DEBUG
