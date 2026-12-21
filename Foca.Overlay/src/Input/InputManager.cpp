#include "pch.h"
#include "InputManager.h"

#include <cstdint>

#include "InputEvent.h"
#include "Core/Log.h"
#include "Windowing/Model/WindowInfo.h"
#include "Windowing/Tracking/WindowManager.h"


namespace Foca::Input
{
    InputManager::InputManager(Windowing::WindowManager& window_manager)
        : window_manager_(window_manager)
    {
    }

    namespace
    {
        bool IsDown(int virtual_key)
        {
            return (::GetAsyncKeyState(virtual_key) & 0x8000) != 0;
        }

        bool AreLayerKeysDown()
        {
            return IsDown(VK_CONTROL) && IsDown(VK_SHIFT);
        }
    }

    void InputManager::Start()
    {
        mouse_hook_.Start([this](const MouseEvent& event)
        {
            return HandleMouseInput(event);
        });

        window_manager_.SetWindowFocusedCallback([this](HWND hwnd) { OnWindowFocused(hwnd); });
    }

    InputManager::~InputManager()
    {
        Stop();
    }

    void InputManager::Stop()
    {
        window_manager_.SetWindowFocusedCallback(nullptr);
        mouse_hook_.Stop();
    }

    void InputManager::OnWindowFocused(HWND hwnd)
    {
        // Windows doesn't show the mouse hook clicks on the windows of a program that runs as
        // administrator. The click still gives the window the focus, so take that as the click.
        if (!AreLayerKeysDown() || !Windowing::RunsAsAdministrator(hwnd))
            return;

        // GetAsyncKeyState() reads the physical buttons.
        const bool swapped = ::GetSystemMetrics(SM_SWAPBUTTON) != 0;

        MouseEvent event{ .hwnd = hwnd };

        if (IsDown(swapped ? VK_RBUTTON : VK_LBUTTON))
            event.type = MouseEvent::Type::LeftClick;
        else if (IsDown(swapped ? VK_LBUTTON : VK_RBUTTON))
            event.type = MouseEvent::Type::RightClick;
        else
            return;

        // The window that was in use on that screen before the click.
        for (const HWND previous : window_manager_.GetWindowMonitor().GetFocusHistory())
        {
            if (previous != hwnd && window_manager_.AreOnSameScreen(previous, hwnd))
            {
                FOCA_LOG_DEBUG("OnWindowFocused: Taking the focus of an admin window as a click.");
                HandleLayerClick(event, previous);
                return;
            }
        }
    }

    bool InputManager::HandleMouseInput(const MouseEvent& event)
    {
        FOCA_LOG_DEBUG(
            "Received MouseEvent: type={}, hwnd={}",
            static_cast<int>(event.type),
            fmt::ptr(event.hwnd));

        if (!AreLayerKeysDown())
            return false;

        // Each screen has its own. The click is about the layer in use on the screen it was on.
        return HandleLayerClick(event, window_manager_.GetLastUsedWindowOnScreenOf(event.hwnd));
    }

    bool InputManager::HandleLayerClick(const MouseEvent& event, HWND last_used)
    {
        const auto focused_layer_id = window_manager_.GetWindowLayerId(last_used);
        if (!focused_layer_id)
        {
            FOCA_LOG_DEBUG("HandleLayerClick: No focused layer. Ignoring the click.");
            return false;
        }

        const auto clicked_layer_id = window_manager_.GetWindowLayerId(event.hwnd);
        if (!clicked_layer_id)
        {
            // For example the desktop or the taskbar.
            FOCA_LOG_DEBUG("HandleLayerClick: Clicked window has no layer. Ignoring the click.");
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
                            "HandleLayerClick: Moving focus to HWND={:#x} in the same layer.",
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
