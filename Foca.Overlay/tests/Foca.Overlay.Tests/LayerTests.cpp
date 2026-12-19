#include "pch.h"

#include <gtest/gtest.h>

#include "Windowing/Model/LayerModel.h"
#include "Windowing/Policy/ZOrderPlanner.h"
#include "Windowing/Tracking/WindowRegistry.h"

using namespace Foca::Windowing;

namespace
{
    // Only compared, never passed to Windows.
    HWND Window(std::intptr_t id) { return reinterpret_cast<HWND>(id); }

    const HWND A = Window(1);
    const HWND B = Window(2);
    const HWND C = Window(3);
    const HWND Overlay = Window(99);

    using Windows = std::vector<HWND>;
}


TEST(LayerModel, EmptyLayersDisappear)
{
    LayerModel model;
    const auto a = model.AssignToNewLayer(A);
    const auto b = model.AssignToNewLayer(B);

    EXPECT_TRUE(model.MoveToLayer(A, b));

    EXPECT_FALSE(model.HasLayer(a));
    EXPECT_EQ(model.LayerOf(A), b);
    EXPECT_EQ(model.WindowsOf(b)->size(), 2u);

    EXPECT_TRUE(model.RemoveWindow(A));
    EXPECT_TRUE(model.RemoveWindow(B));
    EXPECT_TRUE(model.Layers().empty());
}

TEST(LayerModel, PoppingAWindowThatIsAloneKeepsItsLayer)
{
    LayerModel model;
    const auto a = model.AssignToNewLayer(A);
    EXPECT_EQ(model.PopToNewLayer(A), a);

    model.AssignToNewLayer(B);
    model.MoveToLayer(B, a);

    const auto popped = model.PopToNewLayer(B);
    ASSERT_TRUE(popped);
    EXPECT_NE(*popped, a);
    EXPECT_EQ(model.LayerOf(A), a);
}

TEST(LayerModel, MergeMovesEveryWindow)
{
    LayerModel model;
    const auto a = model.AssignToNewLayer(A);
    const auto b = model.AssignToNewLayer(B);

    EXPECT_FALSE(model.MergeLayers(a, a));
    EXPECT_TRUE(model.MergeLayers(a, b));

    EXPECT_EQ(model.LayerOf(A), b);
    EXPECT_FALSE(model.HasLayer(a));
}

TEST(LayerModel, UnknownWindowsAndLayersAreReported)
{
    LayerModel model;
    const auto a = model.AssignToNewLayer(A);

    EXPECT_EQ(model.LayerOf(nullptr), std::nullopt);
    EXPECT_EQ(model.PopToNewLayer(B), std::nullopt);
    EXPECT_FALSE(model.RemoveWindow(B));
    EXPECT_FALSE(model.MoveToLayer(A, a + 1));
    EXPECT_EQ(model.LayerOf(A), a) << "A failed move must not remove the window.";

    // For example a window that closed just before the GUI moved it.
    EXPECT_FALSE(model.MoveToLayer(B, a));
    EXPECT_FALSE(model.ContainsWindow(B));
    EXPECT_EQ(model.WindowsOf(a)->size(), 1u);
}


TEST(ZOrderPlanner, PutsFocusedWindowFirstAndOverlayBelowItsLayer)
{
    LayerModel model;
    const auto layer = model.AssignToNewLayer(A);
    model.AssignToNewLayer(B);
    model.AssignToNewLayer(C);
    model.MoveToLayer(C, layer);

    const Windows os_order{ B, A, C };

    EXPECT_EQ(PlanFocusedLayerZOrder(model, os_order, C, Overlay), (Windows{ C, A, Overlay }));
}

TEST(ZOrderPlanner, PlansNothingForAWindowWithoutALayer)
{
    const Windows os_order{ A };

    EXPECT_TRUE(PlanFocusedLayerZOrder(LayerModel{}, os_order, A, Overlay).empty());
}

TEST(ZOrderPlanner, SnapshotOrdersLayersByTheirTopWindow)
{
    LayerModel model;
    const auto a = model.AssignToNewLayer(A);
    const auto b = model.AssignToNewLayer(B);
    model.AssignToNewLayer(C);
    model.MoveToLayer(C, a);

    const Windows os_order{ B, Window(50), C, A };
    const auto snapshot = BuildLayersSnapshot(model, os_order);

    ASSERT_EQ(snapshot.layers_top_to_bottom.size(), 2u);
    EXPECT_EQ(snapshot.layers_top_to_bottom[0].id, b);
    EXPECT_EQ(snapshot.layers_top_to_bottom[1].id, a);
    EXPECT_EQ(snapshot.layers_top_to_bottom[1].windows_top_to_bottom, (Windows{ C, A }));
}


TEST(WindowRegistry, FocusHistoryIsNewestFirstWithoutDuplicates)
{
    WindowRegistry registry(2);

    EXPECT_TRUE(registry.SetFocused(A));
    EXPECT_FALSE(registry.SetFocused(A)) << "Already focused.";
    registry.SetFocused(B);
    registry.SetFocused(A);
    EXPECT_EQ(registry.GetFocusHistory(), (std::deque<HWND>{ A, B }));

    registry.SetFocused(C);
    EXPECT_EQ(registry.GetFocusHistory(), (std::deque<HWND>{ C, A })) << "Limited to 2.";
}

TEST(WindowRegistry, KnowsIfAnyWindowIsOpen)
{
    WindowRegistry registry;
    EXPECT_FALSE(registry.HasOpenWindow());

    registry.Track({ .hwnd = A });
    registry.Track({ .hwnd = B, .minimized = true });
    EXPECT_TRUE(registry.HasOpenWindow());

    EXPECT_TRUE(registry.SetMinimized(A, true));
    EXPECT_FALSE(registry.SetMinimized(A, true)) << "Already minimized.";
    EXPECT_FALSE(registry.SetMinimized(C, false)) << "Not tracked.";
    EXPECT_FALSE(registry.HasOpenWindow());

    registry.SetMinimized(B, false);
    EXPECT_TRUE(registry.HasOpenWindow());

    registry.Untrack(B);
    EXPECT_FALSE(registry.HasOpenWindow());
}

TEST(WindowRegistry, UntrackingForgetsTheFocus)
{
    WindowRegistry registry;
    registry.Track({ .hwnd = A });
    registry.SetFocused(A);

    EXPECT_TRUE(registry.Untrack(A));

    EXPECT_FALSE(registry.IsTracked(A));
    EXPECT_EQ(registry.GetFocused(), nullptr);
    EXPECT_TRUE(registry.GetFocusHistory().empty());
}
