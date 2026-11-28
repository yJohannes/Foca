#include "pch.h"
#include "Windowing/WindowFilter.h"

#include <string_view>

#include <dwmapi.h>

#include "Core/Log.h"
#include "Windowing/WindowInfo.h"

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "dwmapi.lib")


namespace Foca::Windowing
{
    WindowFilter::WindowFilter()
        : predicate_(&WindowFilter::IsUserFacingWindow)
    {
    }

    WindowFilter::WindowFilter(Predicate predicate)
        : predicate_(std::move(predicate))
    {
    }

    bool WindowFilter::Accepts(HWND hwnd) const
    {
        return predicate_(hwnd);
    }

    bool WindowFilter::IsApplicationFrameWindow(HWND hwnd)
    {
        wchar_t class_name[256]{};

        ::GetClassNameW(hwnd, class_name, std::size(class_name));

        return wcscmp(class_name, L"ApplicationFrameWindow") == 0;
    }

    bool WindowFilter::IsUserFacingWindow(HWND hwnd)
    {
        auto reject = [&](std::string_view reason)
        {
            FOCA_LOG_TRACE(
                "Rejected foreground HWND={:#x} for the reason: {}",
                reinterpret_cast<std::uintptr_t>(hwnd),
                reason);

            LogWindowInfo(QueryWindowInfo(hwnd));

            FOCA_LOG_TRACE("");

            return false;
        };

        if (!hwnd || !::IsWindow(hwnd))
            return reject("Rejected: invalid HWND");

        /*
         * Only visible windows are considered user-facing.
         */
        if (!::IsWindowVisible(hwnd))
            return reject("Rejected: not visible");

        /*
         * Don't include child windows.
         */
        const auto style = ::GetWindowLongPtrW(hwnd, GWL_STYLE);
        if (style & WS_CHILD)
            return reject("Rejected: WS_CHILD");

        /*
         * Don't include tool/helper windows.
         */
        const auto ex_style = ::GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
        if (ex_style & WS_EX_TOOLWINDOW)
            return reject("Rejected: WS_EX_TOOLWINDOW");

        /*
         * THIS COULD CAUSE PROBLEMS WITH CERTAIN APPS.
         * IT WAS ADDED DUE TO BROWSER TOOLTIPS STEALING FOCUS.
         */
        if (ex_style & WS_EX_NOACTIVATE)
            return reject("Rejected: WS_EX_NOACTIVATE");

        /*
         * Don't include owned popup/helper windows.
         */
        HWND owner_hwnd = ::GetWindow(hwnd, GW_OWNER);
        if (owner_hwnd)
        {
            reject("");

            FOCA_LOG_DEBUG(
                "Rejected: owner HWND={:#x}",
                reinterpret_cast<std::uintptr_t>(owner_hwnd));

            return false;
        }

        /*
         * Don't include DWM-cloaked windows.
         *
         * This is useful for windows belonging to applications that are
         * currently hidden/suspended by the shell or virtual desktop
         * infrastructure.
         */
        DWORD cloaked = 0;

        const HRESULT hr = ::DwmGetWindowAttribute(
            hwnd,
            DWMWA_CLOAKED,
            &cloaked,
            sizeof(cloaked));

        if (SUCCEEDED(hr) && cloaked)
        {
            if (!IsApplicationFrameWindow(hwnd))
            {
                FOCA_LOG_DEBUG("Rejected: cloaked={} + not ApplicationFrameWindow", cloaked);
                return reject("owned window");
            }
        }

        return true;
    }
}
