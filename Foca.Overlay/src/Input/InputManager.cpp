#include "pch.h"
#include "InputManager.h"

#include <utility>

#include "InputEvent.h"
#include "Core/Log.h"
#include "Windowing/Tracking/WindowManager.h"


namespace Foca::Input
{
    ClickAction DecideClick(const MouseEvent& event, const ClickContext& context)
    {
        if (!context.dimming_on)
            return ClickAction::PassOn;

        // Without a layer it is for example the desktop or the taskbar.
        if (!context.layer_in_use || !context.clicked_layer)
            return ClickAction::PassOn;

        // Programs have their own uses for Ctrl+Shift+click, such as opening a link in a new tab.
        if (event.hwnd == context.window_in_use)
            return ClickAction::PassOn;

        if (event.type == MouseEvent::Type::RightClick)
            return ClickAction::Split;

        return context.clicked_layer == context.layer_in_use ? ClickAction::TakeOut : ClickAction::Add;
    }

    InputManager::InputManager(Windowing::WindowManager& window_manager, std::function<bool(HWND)> is_dimming_on)
        : window_manager_(window_manager)
        , is_dimming_on_(std::move(is_dimming_on))
    {
    }

    void InputManager::Start()
    {
        mouse_hook_.Start([this](const MouseEvent& event)
        {
            return HandleMouseInput(event);
        });
    }

    InputManager::~InputManager()
    {
        Stop();
    }

    void InputManager::Stop()
    {
        mouse_hook_.Stop();
    }

    bool InputManager::HandleMouseInput(MouseEvent event)
    {
        FOCA_LOG_DEBUG(
            "Received MouseEvent: type={}, hwnd={}",
            static_cast<int>(event.type),
            fmt::ptr(event.hwnd));

        const bool ctrl_down =
            (::GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;

        const bool shift_down =
            (::GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;

        if (!(ctrl_down && shift_down))
            return false;

        // The overlay is in the way when the user turned off clicking through it.
        event.hwnd = window_manager_.SkipOverlay(event.hwnd, event.point);

        // Each screen has its own. The click is about the layer in use on the screen it was on.
        const HWND window_in_use = window_manager_.GetLastUsedWindowOnScreenOf(event.hwnd);
        const auto layer_in_use = window_manager_.GetWindowLayerId(window_in_use);
        const auto clicked_layer = window_manager_.GetWindowLayerId(event.hwnd);

        const auto action = DecideClick(event, {
            .dimming_on = is_dimming_on_(event.hwnd),
            .window_in_use = window_in_use,
            .layer_in_use = layer_in_use,
            .clicked_layer = clicked_layer });

        switch (action)
        {
        case ClickAction::PassOn:
            FOCA_LOG_DEBUG("HandleMouseInput: Leaving the click to the program.");
            return false;

        case ClickAction::Split:
            window_manager_.BreakLayer(event.hwnd, *clicked_layer);
            return true;

        case ClickAction::TakeOut:
            window_manager_.MoveWindowToNewLayer(event.hwnd);
            break;

        case ClickAction::Add:
            window_manager_.MoveWindowToExistingLayer(event.hwnd, *layer_in_use);
            break;
        }

        window_manager_.ApplyFocusedLayerZOrder();
        return true;
    }
}
