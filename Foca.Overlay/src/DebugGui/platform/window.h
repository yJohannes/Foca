#pragma once

struct GLFWwindow;


namespace Foca::Debug
{
    /// @brief The platform native window and rendering interface
    class Window
    {
    public:
        Window() = default;
        Window(const Window&) = delete;
        Window& operator=(const Window&) = delete;
        Window(Window&&) = delete;
        Window& operator=(Window&&) = delete;
        ~Window();

        bool Initialize();

        [[nodiscard]] bool ShouldClose() const;
        void PollEvents();
        void Close();

        void BeginFrame();
        void EndFrame();

        [[nodiscard]] float GetDpiScale() const;
        [[nodiscard]] float GetWindowDevicePixelRatio() const;

    private:
        GLFWwindow* handle_ = nullptr;
    };
}
