#pragma once

#ifdef _DEBUG

#include <atomic>
#include <stop_token>
#include <thread>

namespace Foca::Debug
{
    // Owns the debug GUI thread and everything GLFW/ImGui lives on it.
    // Stop() (or destruction) signals the thread, then joins it.
    class WindowManager
    {
    public:
        WindowManager() = default;
        ~WindowManager();

        WindowManager(const WindowManager&) = delete;
        WindowManager& operator=(const WindowManager&) = delete;

        void Start();
        void Stop();

        bool IsRunning() const noexcept { return running_.load(); }

    private:
        void ThreadMain(std::stop_token stop_token);

        std::jthread thread_;
        std::atomic<bool> running_{false};
    };
}

#endif // _DEBUG
