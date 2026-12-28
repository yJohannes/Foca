#pragma once

#include <deque>
#include <functional>
#include <optional>
#include <span>
#include <vector>

#include <Windows.h>

#include "Windowing/Model/LayerModel.h"


namespace Foca::Windowing
{
    /*
     * Every screen has its own overlay and its own last used window, so using a window on
     * one screen changes nothing on the others.
     *
     * Windows has a single z-order for all screens. That is enough: an overlay covers only
     * its own screen, so it only has to be in the right place among the windows there.
     *
     * Like ZOrderPlanner, these are pure functions. A window is on the screen that most of it is on.
     */

    using ScreenOf = std::function<HMONITOR(HWND)>;

    /// @brief The used windows, newest first, and then the open windows that haven't been used,
    /// topmost first. So a screen nobody has used yet lights its topmost window.
    ///
    /// @param used_windows See WindowMonitor::GetUsedWindows(). If it is empty, no window is
    /// focused and the result is empty too.
    /// @param open_windows Top to bottom.
    std::vector<HWND> OrderByUse(
        std::span<const HWND> used_windows,
        std::span<const HWND> open_windows);

    /// @brief The last used window on a screen, or nullptr.
    /// @param used_windows Newest first. See OrderByUse().
    HWND FindLastUsedWindow(
        std::span<const HWND> used_windows,
        const ScreenOf& screen_of,
        HMONITOR screen);

    struct LayerToggle
    {
        HWND hwnd = nullptr;                // the focused window
        std::optional<LayerId> join_layer;  // nullopt = take it out, to a layer of its own
    };

    /// @brief What the layer shortcut does. The focused window is taken out if other open windows
    /// of its layer are on its screen. If it is the only one, it joins the layer of the window
    /// that was used before it on the same screen.
    ///
    /// Only windows on the screen count, so the user can see which of the two will happen.
    ///
    /// @param used_windows Newest first, starting with the focused window. See OrderByUse().
    /// @return nullopt if there is nothing to do.
    std::optional<LayerToggle> PlanLayerToggle(
        const LayerModel& model,
        std::span<const HWND> used_windows,
        const ScreenOf& screen_of);

    enum class Screens
    {
        All,
        AllButFocused, // leaves out the screen with the focused window
        OutOfOrder,    // only the screens where something moved, also the focused one
    };

    /// @brief What to restack on each screen, see PlanFocusedLayerZOrder(). Screens that are
    /// in order already are left out, except the one with the focused window, unless
    /// `screens` is OutOfOrder.
    ///
    /// @param z_order Tracked windows and the overlays, top to bottom.
    /// @param used_windows Newest first, starting with the focused window. Nothing is planned
    /// if it is empty.
    std::vector<std::vector<HWND>> PlanScreens(
        const LayerModel& model,
        std::span<const HWND> z_order,
        std::span<const HWND> overlays,
        std::span<const HWND> used_windows,
        const ScreenOf& screen_of,
        Screens screens);
}
