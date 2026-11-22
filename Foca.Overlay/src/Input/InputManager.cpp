#include "Core/Assert.h"
#include "Windowing/Core/Types.h"
#include "pch.h"

#include "InputManager.h"

#include "Services.h"

#include "Core/Assert.h"
#include "Core/Log.h"
#include "Windowing/WindowManager.h"


namespace Foca::Input
{
    InputManager* InputManager::s_Instance = nullptr;

    void InputManager::Initialize(Foca::Windowing::WindowManager& wm)
    {
        FOCA_LOG_DEBUG("Initializing InputManager");

        m_HookThread = std::thread([this]()
        {
            s_Instance = this;

            m_MouseHook = ::SetWindowsHookExW(
                WH_MOUSE_LL,
                &InputManager::MouseHookProc,
                nullptr,
                0
            );

            if (!m_MouseHook)
            {
                FOCA_LOG_ERROR(
                    "Failed to install mouse hook: {}",
                    ::GetLastError()
                );
                return;
            }

            FOCA_LOG_DEBUG("Installed mouse hook succesfully.");

            MSG msg{};

            while (::GetMessageW(&msg, nullptr, 0, 0) > 0)
            {
                ::TranslateMessage(&msg);
                ::DispatchMessageW(&msg);
            }

            ::UnhookWindowsHookEx(m_MouseHook);
            m_MouseHook = nullptr;
        });
    }

    LRESULT CALLBACK InputManager::MouseHookProc(int nCode, WPARAM wParam, LPARAM lParam)
    {
        if (s_Instance)
        {
            return s_Instance->HandleMouseInput(
                nCode,
                wParam,
                lParam);
        }

        return ::CallNextHookEx(nullptr, nCode, wParam, lParam);
    }

    LRESULT InputManager::HandleMouseInput(int nCode, WPARAM wParam, LPARAM lParam)
    {
        if (nCode == HC_ACTION)
        {
            switch (wParam)
            {
            case WM_LBUTTONDOWN:
                FOCA_LOG_INFO("Left mouse down");
                break;

            case WM_RBUTTONDOWN:
                FOCA_LOG_INFO("Right mouse down");
                break;
            }
        }

        if (nCode == HC_ACTION)
        {
            const bool ctrlDown =
                (::GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;

            const bool shiftDown =
                (::GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;

            if (ctrlDown && shiftDown)
            {
                if (wParam == WM_LBUTTONDOWN)
                {
                    auto* info = reinterpret_cast<MSLLHOOKSTRUCT*>(lParam);

                    HWND hwnd = ::WindowFromPoint(info->pt);
                    hwnd = ::GetAncestor(hwnd, GA_ROOT);

                    FOCA_LOG_INFO(
                        "MouseHookProc: Ctrl + Shift + LClick detected on HWND={:#x}",
                        reinterpret_cast<std::uintptr_t>(hwnd));

                    const auto topLayerId = Foca::Services::WindowManager().GetFocusedLayerId();

                    FOCA_ASSERT(topLayerId, "HandleMouseInput: topLayerId is nullopt.");

                    Foca::Services::WindowManager().SetLayer(
                        hwnd,
                        *topLayerId);
                    Foca::Services::WindowManager().UpdateZOrder();

                    Foca::Services::Audio().Play("select");

                    return 1; // Consume click.
                }

                if (wParam == WM_RBUTTONDOWN)
                {
                    auto* info = reinterpret_cast<MSLLHOOKSTRUCT*>(lParam);

                    HWND hwnd = ::WindowFromPoint(info->pt);
                    hwnd = ::GetAncestor(hwnd, GA_ROOT);

                    FOCA_LOG_INFO(
                        "MouseHookProc: Ctrl + Shift + RClick detected on HWND={:#x}",
                        reinterpret_cast<std::uintptr_t>(hwnd));

                    Foca::Services::WindowManager().PopWindow(hwnd);

                    Foca::Services::Audio().Play("deselect");

                    return 1; // Consume click.
                }
            }
        }

        return ::CallNextHookEx(nullptr, nCode, wParam, lParam);

    }
}
