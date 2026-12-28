#pragma once

#include <functional>
#include <optional>

#include <Windows.h>

#include "InputEvent.h"
#include "MouseHook.h"
#include "Windowing/Model/LayerModel.h"


namespace Foca::Windowing
{
    class WindowManager;
}

namespace Foca::Input
{
    enum class ClickAction
    {
        PassOn, // the program that was clicked gets it
        Add,
        TakeOut,
        Split,
    };

    struct ClickContext
    {
        bool dimming_on = false; // on the screen that was clicked
        HWND window_in_use = nullptr; // the last used window on the screen that was clicked
        std::optional<Windowing::LayerId> layer_in_use;
        std::optional<Windowing::LayerId> clicked_layer;
    };

    /// What a Ctrl+Shift+click does.
    ClickAction DecideClick(const MouseEvent& event, const ClickContext& context);

    class InputManager
    {
    public:
        /// The window manager must outlive this object.
        /// @param is_dimming_on Whether the screen of a window is dimmed. Asked at each
        /// Ctrl+Shift+click, on the thread that called Start().
        InputManager(Windowing::WindowManager& window_manager, std::function<bool(HWND)> is_dimming_on);
        ~InputManager();

        InputManager(const InputManager&) = delete;
        InputManager& operator=(const InputManager&) = delete;

        /// Starts listening to mouse clicks. The calling thread must run a message loop.
        void Start();
        void Stop();

        /// @return true if the click was for Foca, so the program doesn't get it.
        bool HandleMouseInput(MouseEvent event);

    private:
        Windowing::WindowManager& window_manager_;
        std::function<bool(HWND)> is_dimming_on_;
        MouseHook mouse_hook_;
    };
}

