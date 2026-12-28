#include "pch.h"
#include "ScreenPlanner.h"

#include <algorithm>

#include "ZOrderPlanner.h"


namespace Foca::Windowing
{
    std::vector<HWND> OrderByUse(
        std::span<const HWND> used_windows,
        std::span<const HWND> open_windows)
    {
        std::vector<HWND> result(used_windows.begin(), used_windows.end());

        if (result.empty())
            return result;

        std::ranges::copy_if(
            open_windows,
            std::back_inserter(result),
            [&](HWND hwnd) { return std::ranges::find(used_windows, hwnd) == used_windows.end(); });

        return result;
    }

    HWND FindLastUsedWindow(
        std::span<const HWND> used_windows,
        const ScreenOf& screen_of,
        HMONITOR screen)
    {
        const auto it = std::ranges::find_if(
            used_windows,
            [&](HWND hwnd) { return screen_of(hwnd) == screen; });

        return it == used_windows.end() ? nullptr : *it;
    }

    std::optional<LayerToggle> PlanLayerToggle(
        const LayerModel& model,
        std::span<const HWND> used_windows,
        const ScreenOf& screen_of)
    {
        if (used_windows.empty())
            return std::nullopt;

        const HWND focused = used_windows.front();
        const auto layer_id = model.LayerOf(focused);

        if (!layer_id)
            return std::nullopt;

        const HMONITOR screen = screen_of(focused);
        HWND previous = nullptr;

        for (const HWND hwnd : used_windows.subspan(1))
        {
            if (screen_of(hwnd) != screen)
                continue;

            if (model.LayerOf(hwnd) == layer_id)
                return LayerToggle{ focused, std::nullopt };

            if (!previous)
                previous = hwnd;
        }

        const auto previous_layer_id = model.LayerOf(previous);

        if (!previous_layer_id)
            return std::nullopt;

        return LayerToggle{ focused, previous_layer_id };
    }

    std::vector<std::vector<HWND>> PlanScreens(
        const LayerModel& model,
        std::span<const HWND> z_order,
        std::span<const HWND> overlays,
        std::span<const HWND> used_windows,
        const ScreenOf& screen_of,
        Screens screens)
    {
        std::vector<std::vector<HWND>> plans;

        if (used_windows.empty())
            return plans;

        const HMONITOR focused_screen = screen_of(used_windows.front());

        for (const HWND overlay : overlays)
        {
            const HMONITOR screen = screen_of(overlay);
            const bool is_focused_screen = screen == focused_screen;

            if (is_focused_screen && screens == Screens::AllButFocused)
                continue;

            const HWND last_used = FindLastUsedWindow(used_windows, screen_of, screen);

            if (!last_used)
                continue;

            std::vector<HWND> on_screen;
            std::ranges::copy_if(
                z_order,
                std::back_inserter(on_screen),
                [&](HWND hwnd) { return screen_of(hwnd) == screen; });

            auto plan = PlanFocusedLayerZOrder(model, on_screen, last_used, overlay);

            if (plan.empty())
                continue;

            // Don't touch the windows of other programs on a screen where nothing changed.
            const bool check_order = !is_focused_screen || screens == Screens::OutOfOrder;

            if (check_order && !std::ranges::search(on_screen, plan).empty())
                continue;

            plans.push_back(std::move(plan));
        }

        return plans;
    }
}
