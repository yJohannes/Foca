#include "pch.h"
#include "InputManager.h"

#include <cstdint>

#include "InputEvent.h"
#include "App/Services.h"
#include "Core/Log.h"


namespace Foca::Input
{
    InputManager::InputManager()
    {
        mouse_hook_.Start([this](const MouseEvent& event)
        {
            return HandleMouseInput(event);
        });
    }

    InputManager::~InputManager()
    {
        mouse_hook_.Stop();
    }

    bool InputManager::HandleMouseInput(const MouseEvent& event)
    {
        auto& window_manager = Foca::Services::WindowManager();
        auto& audio = Foca::Services::Audio();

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

        const auto focused_layer_id = window_manager.GetFocusedLayerId();
        if (!focused_layer_id)
        {
            FOCA_LOG_DEBUG("HandleMouseInput: No focused layer. Ignoring the click.");
            return false;
        }

        const auto clicked_layer_id
            = Foca::Services::WindowManager().GetWindowLayerId(event.hwnd);
        if (!clicked_layer_id)
        {
            // For example the desktop or the taskbar.
            FOCA_LOG_DEBUG("HandleMouseInput: Clicked window has no layer. Ignoring the click.");
            return false;
        }

        if (event.type == MouseEvent::Type::RightClick)
        {
            window_manager.BreakLayer(event.hwnd, *clicked_layer_id);
            return true;
        }

        // If already in layer pop it out else add
        if (*focused_layer_id == window_manager.GetWindowLayerId(event.hwnd))
        {
            // If window itself is focused, pop it but move focus to
            // another window in the layer if possible.
            if (window_manager.GetFocusedWindow() == event.hwnd)
            {
                const auto focus_history =
                    window_manager.GetWindowMonitor().GetFocusHistory();

                // Get previously focused window in the same layer and focus it.
                for (const HWND h : focus_history)
                {
                    if (h == event.hwnd)
                        continue;

                    const auto layer_id = window_manager.GetWindowLayerId(h);
                    if (layer_id && *layer_id == *focused_layer_id)
                    {
                        FOCA_LOG_INFO(
                            "HandleMouseInput: Moving focus to HWND={:#x} in the same layer.",
                            reinterpret_cast<std::uintptr_t>(h));
                        window_manager.FocusWindow(h);
                        break;
                    }
                }
            }
            window_manager.MoveWindowToNewLayer(event.hwnd);
            window_manager.ApplyFocusedLayerZOrder();

            audio.Play("deselect");
        }
        else
        {
            window_manager.MoveWindowToExistingLayer(event.hwnd, *focused_layer_id);
            window_manager.ApplyFocusedLayerZOrder();

            audio.Play("select");
        }

        return true;
    }
}
