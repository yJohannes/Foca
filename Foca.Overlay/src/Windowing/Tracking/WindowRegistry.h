#pragma once

#include <deque>
#include <optional>
#include <unordered_map>
#include <vector>

#include <Windows.h>

#include "Windowing/Model/WindowInfo.h"


namespace Foca::Windowing
{
    /*
     * Keeps track of which windows are tracked, which one is focused,
     * and the recent focus history.
     *
     * No OS calls, no logging, no callbacks and no locking. The owner
     * (WindowMonitor) is responsible for synchronization.
     */
    class WindowRegistry
    {
    public:
        /// @brief Stores (or overwrites) the info for a window.
        /// @return true if the window was newly added.
        bool Track(const WindowInfo& window_info);

        /// @brief Removes the window from tracking, focus history and focus.
        /// @return true if the window was tracked.
        bool Untrack(HWND hwnd);

        /// @brief Marks hwnd as focused and moves it to the front of the history.
        /// @return false if hwnd was already the focused window (nothing changed).
        bool SetFocused(HWND hwnd);

        void ClearFocus();

        /// @return false if nothing changed or the window isn't tracked.
        bool SetMinimized(HWND hwnd, bool minimized);

        /// @return false if nothing changed or the window isn't tracked.
        bool SetCloaked(HWND hwnd, bool cloaked);

        /// @return true if at least one tracked window is open: not minimized or cloaked.
        bool HasOpenWindow() const;

        bool IsTracked(HWND hwnd) const;

        /// @return true if the window is tracked and open: not minimized or cloaked.
        bool IsOpen(HWND hwnd) const;

        std::optional<WindowInfo> Find(HWND hwnd) const;

        std::vector<WindowInfo> GetWindows() const;
        std::unordered_map<HWND, WindowInfo> GetWindowsMap() const;

        HWND GetFocused() const;
        std::deque<HWND> GetFocusHistory() const;

        /// @brief The focus history without minimized windows, starting with the focused window.
        /// Empty if no window is focused.
        std::vector<HWND> GetUsedWindows() const;

    private:
        std::unordered_map<HWND, WindowInfo> tracked_windows_;
        std::deque<HWND> focus_history_; // newest first, only tracked windows

        /*
         * The HWND that is currently considered the user's
         * foreground/focused application window.
         */
        HWND focused_hwnd_ = nullptr;
    };
}
