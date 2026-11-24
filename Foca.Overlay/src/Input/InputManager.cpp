#include "pch.h"
#include "InputManager.h"

#include <cstdint>

#include "InputEvent.h"
#include "Services.h"
#include "Core/Assert.h"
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

        const auto focused_layer_id = Foca::Services::WindowManager().GetFocusedLayerId();
        FOCA_ASSERT(focused_layer_id, "HandleMouseInput: topLayerId is nullopt.");

        const auto clicked_layer_id
            = Foca::Services::WindowManager().GetWindowLayerId(event.hwnd);
        FOCA_ASSERT(clicked_layer_id, "HandleMouseInput: Clicked window has no layer assigned.");

        if (event.type == MouseEvent::Type::RightClick)
        {
            Foca::Services::WindowManager().SeparateAllWindowsFromLayer(*clicked_layer_id);
            Foca::Services::WindowManager().ApplyFocusedLayerZOrder();
            Foca::Services::WindowManager().FocusWindow(event.hwnd); // TODO: maybe not use this

            return true;
        }

        // If already in layer pop it out else add
        if (*focused_layer_id == Foca::Services::WindowManager().GetWindowLayerId(event.hwnd))
        {
            // If window itself is focused, pop it but move focus to
            // another window in the layer if possible.
            if (Foca::Services::WindowManager().GetFocusedWindow() == event.hwnd)
            {
                const auto focus_history =
                    Foca::Services::WindowManager().GetWindowMonitor().GetFocusHistory();

                // Get previously focused window in the same layer and focus it.
                for (const HWND h : focus_history)
                {
                    if (h == event.hwnd)
                        continue;

                    const auto layer_id = Foca::Services::WindowManager().GetWindowLayerId(h);
                    if (layer_id && *layer_id == *focused_layer_id)
                    {
                        FOCA_LOG_INFO(
                            "HandleMouseInput: Moving focus to HWND={:#x} in the same layer.",
                            reinterpret_cast<std::uintptr_t>(h));
                        Foca::Services::WindowManager().FocusWindow(h);
                        break;
                    }
                }
            }
            Foca::Services::WindowManager().MoveWindowToNewLayer(event.hwnd);
            Foca::Services::WindowManager().ApplyFocusedLayerZOrder();

            Foca::Services::Audio().Play("deselect");
        }
        else
        {
            Foca::Services::WindowManager().MoveWindowToExistingLayer(event.hwnd, *focused_layer_id);
            Foca::Services::WindowManager().ApplyFocusedLayerZOrder();

            Foca::Services::Audio().Play("select");
        }

        return true;
    }
}
