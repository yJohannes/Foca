#include "pch.h"
#include "InputManager.h"

#include <cstdint>

#include "InputEvent.h"
#include "Core/Log.h"
#include "Windowing/Tracking/WindowManager.h"


namespace Foca::Input
{
    InputManager::InputManager(Windowing::WindowManager& window_manager)
        : window_manager_(window_manager)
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

    bool InputManager::HandleMouseInput(const MouseEvent& event)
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

        // Each screen has its own. The click is about the layer in use on the screen it was on.
        const HWND last_used = window_manager_.GetLastUsedWindowOnScreenOf(event.hwnd);

        const auto focused_layer_id = window_manager_.GetWindowLayerId(last_used);
        if (!focused_layer_id)
        {
            FOCA_LOG_DEBUG("HandleMouseInput: No focused layer. Ignoring the click.");
            return false;
        }

        const auto clicked_layer_id = window_manager_.GetWindowLayerId(event.hwnd);
        if (!clicked_layer_id)
        {
            // For example the desktop or the taskbar.
            FOCA_LOG_DEBUG("HandleMouseInput: Clicked window has no layer. Ignoring the click.");
            return false;
        }

        if (event.type == MouseEvent::Type::RightClick)
        {
            window_manager_.BreakLayer(event.hwnd, *clicked_layer_id);
            return true;
        }

        // If already in layer pop it out else add
        if (*focused_layer_id == window_manager_.GetWindowLayerId(event.hwnd))
        {
            // If window itself is focused, pop it but move focus to
            // another window in the layer if possible.
            if (last_used == event.hwnd)
            {
                const auto focus_history =
                    window_manager_.GetWindowMonitor().GetFocusHistory();

                // Get previously focused window in the same layer and focus it.
                for (const HWND h : focus_history)
                {
                    if (h == event.hwnd || !window_manager_.AreOnSameScreen(h, event.hwnd))
                        continue;

                    const auto layer_id = window_manager_.GetWindowLayerId(h);
                    if (layer_id && *layer_id == *focused_layer_id)
                    {
                        FOCA_LOG_INFO(
                            "HandleMouseInput: Moving focus to HWND={:#x} in the same layer.",
                            reinterpret_cast<std::uintptr_t>(h));
                        window_manager_.FocusWindow(h);
                        break;
                    }
                }
            }
            window_manager_.MoveWindowToNewLayer(event.hwnd);
            window_manager_.ApplyFocusedLayerZOrder();
        }
        else
        {
            window_manager_.MoveWindowToExistingLayer(event.hwnd, *focused_layer_id);
            window_manager_.ApplyFocusedLayerZOrder();
        }

        return true;
    }
}
