#pragma once

#include <functional>

#include <Windows.h>


namespace Foca::Windowing
{
    /*
     * Decides which windows are worth tracking.
     *
     * The policy is an injectable predicate, so tests (or a future
     * ProcessBlacklist-based policy) can replace it without touching
     * the rest of the monitoring pipeline.
     */
    class WindowFilter
    {
    public:
        using Predicate = std::function<bool(HWND)>;

        /// @brief Uses IsUserFacingWindow as the policy.
        WindowFilter();
        explicit WindowFilter(Predicate predicate);

        bool Accepts(HWND hwnd) const;

        /// @brief The default policy: visible, top-level, non-tool, non-owned,
        /// non-cloaked application windows.
        static bool IsUserFacingWindow(HWND hwnd);
        static bool IsApplicationFrameWindow(HWND hwnd);

    private:
        Predicate predicate_;
    };
}
