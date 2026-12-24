#include "pch.h"
#include "WindowRegistry.h"

#include <algorithm>

#include "Windowing/Model/WindowInfo.h"


namespace Foca::Windowing
{
    bool WindowRegistry::Track(const WindowInfo& window_info)
    {
        const auto [it, inserted] =
            tracked_windows_.insert_or_assign(
                window_info.hwnd,
                window_info
            );

        return inserted;
    }

    bool WindowRegistry::Untrack(HWND hwnd)
    {
        const auto it = tracked_windows_.find(hwnd);

        if (it == tracked_windows_.end())
            return false;

        tracked_windows_.erase(it);

        // Remove stale references from focus history.
        std::erase(focus_history_, hwnd);

        /*
         * If the focused window was destroyed, clear the cached
         * foreground HWND.
         */
        if (focused_hwnd_ == hwnd)
            focused_hwnd_ = nullptr;

        return true;
    }

    bool WindowRegistry::SetFocused(HWND hwnd)
    {
        /*
         * Avoid reporting duplicate focus changes when the same
         * window generates another foreground event.
         */
        if (focused_hwnd_ == hwnd)
            return false;

        focused_hwnd_ = hwnd;

        std::erase(focus_history_, hwnd);
        focus_history_.push_front(hwnd);

        return true;
    }

    void WindowRegistry::ClearFocus()
    {
        focused_hwnd_ = nullptr;
    }

    bool WindowRegistry::SetMinimized(HWND hwnd, bool minimized)
    {
        const auto it = tracked_windows_.find(hwnd);

        if (it == tracked_windows_.end() || it->second.minimized == minimized)
            return false;

        it->second.minimized = minimized;

        return true;
    }

    bool WindowRegistry::SetCloaked(HWND hwnd, bool cloaked)
    {
        const auto it = tracked_windows_.find(hwnd);

        if (it == tracked_windows_.end() || it->second.cloaked == cloaked)
            return false;

        it->second.cloaked = cloaked;

        return true;
    }

    bool WindowRegistry::HasOpenWindow() const
    {
        return std::ranges::any_of(
            tracked_windows_,
            [](const auto& entry) { return entry.second.IsOpen(); });
    }

    bool WindowRegistry::IsTracked(HWND hwnd) const
    {
        return tracked_windows_.contains(hwnd);
    }

    bool WindowRegistry::IsOpen(HWND hwnd) const
    {
        const auto it = tracked_windows_.find(hwnd);

        return it != tracked_windows_.end() && it->second.IsOpen();
    }

    std::optional<WindowInfo> WindowRegistry::Find(HWND hwnd) const
    {
        const auto it = tracked_windows_.find(hwnd);

        if (it == tracked_windows_.end())
            return std::nullopt;

        return it->second;
    }

    std::vector<WindowInfo> WindowRegistry::GetWindows() const
    {
        std::vector<WindowInfo> window_infos;

        window_infos.reserve(tracked_windows_.size());

        for (const auto& [hwnd, window_info] : tracked_windows_)
            window_infos.push_back(window_info);

        return window_infos;
    }

    std::unordered_map<HWND, WindowInfo> WindowRegistry::GetWindowsMap() const
    {
        return tracked_windows_;
    }

    HWND WindowRegistry::GetFocused() const
    {
        return focused_hwnd_;
    }

    std::deque<HWND> WindowRegistry::GetFocusHistory() const
    {
        return focus_history_;
    }

    std::vector<HWND> WindowRegistry::GetUsedWindows() const
    {
        std::vector<HWND> used_windows;

        if (!focused_hwnd_)
            return used_windows;

        // The focused window counts even if it is minimized: it keeps its place until
        // another window gets the focus.
        for (const HWND hwnd : focus_history_)
        {
            if (IsOpen(hwnd) || hwnd == focused_hwnd_)
                used_windows.push_back(hwnd);
        }

        return used_windows;
    }
}
