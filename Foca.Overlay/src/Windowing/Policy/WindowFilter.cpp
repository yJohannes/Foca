#include "pch.h"
#include "WindowFilter.h"

#include <string_view>

#include <dwmapi.h>

#include "Core/Log.h"
#include "Windowing/Model/WindowInfo.h"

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

                if (Core::Log::IsEnabled(spdlog::level::debug))
                    LogWindowInfo(QueryWindowInfo(hwnd));

                FOCA_LOG_TRACE("");

                return false;
            };

        if (!hwnd || !::IsWindow(hwnd))
            return reject("invalid HWND");

        /*
         * Never accept the desktop or the shell's desktop window (Progman).
         * WorkerW and friends are handled by the blacklist.
         */
        if (hwnd == ::GetDesktopWindow() || hwnd == ::GetShellWindow())
            return reject("shell/desktop window");

        /*
         * Only visible windows are considered user-facing.
         */
        if (!::IsWindowVisible(hwnd))
            return reject("not visible");

        /*
         * Don't include child windows.
         */
        const auto style = ::GetWindowLongPtrW(hwnd, GWL_STYLE);
        if (style & WS_CHILD)
            return reject("WS_CHILD");

        /*
         * Don't include tool/helper windows.
         */
        const auto ex_style = ::GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
        if (ex_style & WS_EX_TOOLWINDOW)
            return reject("WS_EX_TOOLWINDOW");

        /*
         * THIS COULD CAUSE PROBLEMS WITH CERTAIN APPS.
         * IT WAS ADDED DUE TO BROWSER TOOLTIPS STEALING FOCUS.
         */
        if (ex_style & WS_EX_NOACTIVATE)
            return reject("WS_EX_NOACTIVATE");

        /*
         * Don't include owned popup/helper windows.
         */
        if (HWND owner_hwnd = ::GetWindow(hwnd, GW_OWNER))
        {
            FOCA_LOG_DEBUG(
                "Owner HWND={:#x}",
                reinterpret_cast<std::uintptr_t>(owner_hwnd));

            return reject("owned window");
        }

        /*
         * Don't include DWM-cloaked windows.
         *
         * This covers suspended UWP apps, windows on other virtual desktops,
         * and empty ApplicationFrameWindow shells. A UWP app the user is
         * actually looking at has an uncloaked frame, so frame windows get
         * no exception here.
         */
        DWORD cloaked = 0;

        const HRESULT hr = ::DwmGetWindowAttribute(
            hwnd,
            DWMWA_CLOAKED,
            &cloaked,
            sizeof(cloaked));

        if (SUCCEEDED(hr) && cloaked)
        {
            FOCA_LOG_DEBUG("Cloaked flags={}", cloaked);
            return reject("DWM-cloaked");
        }

        return true;
    }
}
