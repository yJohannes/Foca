#include "pch.h"

#include <algorithm>
#include <map>
#include <set>

#include <gtest/gtest.h>

#include "Windowing/Model/LayerModel.h"
#include "Windowing/Policy/ScreenPlanner.h"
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

namespace
{
    /// Places windows like Windows does, except the ones of programs that run as administrator.
    struct FakePlacement
    {
        std::set<HWND> admin_windows;
        Windows placed;

        PlaceWindowAfter Function()
        {
            return [this](HWND hwnd, HWND insert_after_hwnd)
                {
                    if (admin_windows.contains(hwnd) || admin_windows.contains(insert_after_hwnd))
                        return false;

                    placed.push_back(hwnd);
                    return true;
                };
        }
    };
}

TEST(ZOrderPlanner, SkipsAnAdminWindowInsideTheLayer)
{
    FakePlacement placement{ .admin_windows = { B } };

    EXPECT_TRUE(ApplyZOrderPlan(Windows{ A, B, C, Overlay }, placement.Function()));
    EXPECT_EQ(placement.placed, (Windows{ C, Overlay }));
}

// Windows doesn't let the overlay go below a program that runs as administrator, such as Device Manager.
TEST(ZOrderPlanner, ReportsThatTheOverlayCannotGoBelowAFocusedAdminWindow)
{
    FakePlacement placement{ .admin_windows = { A } };

    EXPECT_FALSE(ApplyZOrderPlan(Windows{ A, Overlay }, placement.Function()));
    EXPECT_TRUE(placement.placed.empty());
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
    WindowRegistry registry;

    EXPECT_TRUE(registry.SetFocused(A));
    EXPECT_FALSE(registry.SetFocused(A)) << "Already focused.";
    registry.SetFocused(B);
    registry.SetFocused(A);
    EXPECT_EQ(registry.GetFocusHistory(), (std::deque<HWND>{ A, B }));

    registry.SetFocused(C);
    EXPECT_EQ(registry.GetFocusHistory(), (std::deque<HWND>{ C, A, B }));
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

// The windows on the other virtual desktops are cloaked. Closing the last window on this one
// must leave nothing to dim, but the cloaked windows keep their layers for when they return.
TEST(WindowRegistry, CloakedWindowsAreTrackedButNotOpen)
{
    WindowRegistry registry;
    registry.Track({ .hwnd = A });
    registry.Track({ .hwnd = B });
    registry.SetFocused(B);
    registry.SetFocused(A);

    EXPECT_TRUE(registry.SetCloaked(B, true));
    EXPECT_FALSE(registry.SetCloaked(B, true)) << "Already cloaked.";
    EXPECT_FALSE(registry.SetCloaked(C, true)) << "Not tracked.";
    EXPECT_TRUE(registry.IsTracked(B));
    EXPECT_FALSE(registry.IsOpen(B));
    EXPECT_EQ(registry.GetUsedWindows(), (Windows{ A }));

    registry.Untrack(A);
    EXPECT_FALSE(registry.HasOpenWindow());

    registry.SetCloaked(B, false);
    EXPECT_TRUE(registry.HasOpenWindow());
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

TEST(WindowRegistry, MinimizedWindowsAreNotInUseUnlessFocused)
{
    WindowRegistry registry;

    for (const HWND hwnd : { A, B, C })
    {
        registry.Track({ .hwnd = hwnd });
        registry.SetFocused(hwnd);
    }

    registry.SetMinimized(B, true);
    registry.SetMinimized(C, true);
    EXPECT_EQ(registry.GetUsedWindows(), (Windows{ C, A }));

    registry.Untrack(C);
    EXPECT_TRUE(registry.GetUsedWindows().empty()) << "Nothing is focused.";
}


namespace
{
    /// Two screens with an overlay each, as Windows would stack them.
    class TwoScreens : public testing::Test
    {
    protected:
        const HWND left_overlay_ = Window(101);
        const HWND right_overlay_ = Window(102);
        const HMONITOR left_ = reinterpret_cast<HMONITOR>(std::intptr_t{ 1 });
        const HMONITOR right_ = reinterpret_cast<HMONITOR>(std::intptr_t{ 2 });

        // Left: L1 and L2. Right: R1 and R2.
        const HWND L1 = Window(11), L2 = Window(12), R1 = Window(21), R2 = Window(22);

        LayerModel model_;
        std::map<HWND, HMONITOR> screens_{
            { L1, left_ }, { L2, left_ }, { left_overlay_, left_ },
            { R1, right_ }, { R2, right_ }, { right_overlay_, right_ } };
        Windows z_order_{ L1, L2, R1, R2, left_overlay_, right_overlay_ }; // top to bottom
        Windows used_;
        int moves_ = 0;

        void SetUp() override
        {
            for (const HWND hwnd : { L1, L2, R1, R2 })
                model_.AssignToNewLayer(hwnd);
        }

        Windows ByUse() const
        {
            Windows open = z_order_;
            std::erase_if(open, [this](HWND hwnd) { return hwnd == left_overlay_ || hwnd == right_overlay_; });
            return OrderByUse(used_, open);
        }

        void Restack(Screens screens = Screens::All)
        {
            const auto plans = PlanScreens(
                model_, z_order_, std::vector{ left_overlay_, right_overlay_ }, ByUse(),
                [this](HWND hwnd) { return screens_.at(hwnd); }, screens);

            for (const auto& plan : plans)
            {
                for (std::size_t i = 1; i < plan.size(); ++i, ++moves_)
                {
                    std::erase(z_order_, plan[i]);
                    z_order_.insert(std::ranges::find(z_order_, plan[i - 1]) + 1, plan[i]);
                }
            }
        }

        /// Windows raises the window that gets the focus.
        void Focus(HWND hwnd)
        {
            for (auto* list : { &used_, &z_order_ })
            {
                std::erase(*list, hwnd);
                list->insert(list->begin(), hwnd);
            }

            Restack();
        }

        void Close(HWND hwnd)
        {
            std::erase(used_, hwnd);
            std::erase(z_order_, hwnd);
            model_.RemoveWindow(hwnd);
            Restack(Screens::AllButFocused);
        }

        /// Presses the layer shortcut.
        void ToggleLayer()
        {
            const auto toggle = PlanLayerToggle(model_, ByUse(), [this](HWND hwnd) { return screens_.at(hwnd); });

            if (!toggle)
                return;

            if (toggle->join_layer)
                model_.MoveToLayer(toggle->hwnd, *toggle->join_layer);
            else
                model_.PopToNewLayer(toggle->hwnd);

            Restack();
        }

        void PutInLayerOf(HWND hwnd, HWND other) { model_.MoveToLayer(hwnd, *model_.LayerOf(other)); }

        std::set<HWND> Lit() const
        {
            std::set<HWND> lit;
            std::set<HMONITOR> dimmed_screens;

            for (const HWND hwnd : z_order_)
            {
                if (hwnd == left_overlay_ || hwnd == right_overlay_)
                    dimmed_screens.insert(screens_.at(hwnd));
                else if (!dimmed_screens.contains(screens_.at(hwnd)))
                    lit.insert(hwnd);
            }

            return lit;
        }

        using Set = std::set<HWND>;
    };
}

TEST_F(TwoScreens, AScreenNobodyHasUsedLightsItsTopmostWindow)
{
    Focus(L1);
    EXPECT_EQ(Lit(), (Set{ L1, R1 }));
}

TEST_F(TwoScreens, NothingIsDimmedWhileNoWindowHasTheFocus)
{
    Restack();
    EXPECT_EQ(Lit(), (Set{ L1, L2, R1, R2 }));
}

TEST_F(TwoScreens, FocusOnOneScreenDoesNotChangeTheOther)
{
    Focus(L1);
    Focus(R1);
    EXPECT_EQ(Lit(), (Set{ L1, R1 }));

    Focus(R2);
    EXPECT_EQ(Lit(), (Set{ L1, R2 }));

    Focus(L2);
    EXPECT_EQ(Lit(), (Set{ L2, R2 }));
}

TEST_F(TwoScreens, AScreenInOrderIsLeftAlone)
{
    Focus(L1);
    Focus(R1);

    moves_ = 0;
    Focus(R2);
    EXPECT_EQ(moves_, 1) << "Only the overlay on the right has to move.";
}

// Calculator and other Store apps rise to the top only after the foreground event.
TEST_F(TwoScreens, AWindowThatRisesLateGetsTheOverlayBackBelowIt)
{
    Focus(L1);
    Focus(R1);

    used_.insert(used_.begin(), L2);
    Restack();

    std::erase(z_order_, L2);
    z_order_.insert(z_order_.begin(), L2);
    EXPECT_EQ(Lit(), (Set{ L2, L1, R1 })) << "The overlay stayed where L2 was.";

    Restack(Screens::OutOfOrder);
    EXPECT_EQ(Lit(), (Set{ L2, R1 }));
}

// Restacking changes the order too, which would start it again if it moved anything.
TEST_F(TwoScreens, RestackingScreensThatAreInOrderMovesNothing)
{
    Focus(L1);
    Focus(R1);

    moves_ = 0;
    Restack(Screens::OutOfOrder);
    EXPECT_EQ(moves_, 0);
}

TEST_F(TwoScreens, ALayerOnBothScreensOnlyComesForwardWhereItIsUsed)
{
    PutInLayerOf(R1, L1);
    Focus(R2);
    Focus(L2);
    Focus(L1);
    EXPECT_EQ(Lit(), (Set{ L1, R2 }));

    Focus(R1);
    EXPECT_EQ(Lit(), (Set{ L1, R1 }));
}

TEST_F(TwoScreens, AMovedWindowIsLitOnItsNewScreen)
{
    Focus(L2);
    Focus(R1);
    Focus(L1);

    screens_[L1] = right_;
    Restack();
    EXPECT_EQ(Lit(), (Set{ L1, L2 })) << "L2 was used before it on the left.";
}

TEST_F(TwoScreens, ClosingAWindowLightsThePreviousOneOnItsScreen)
{
    Focus(R1);
    Focus(R2);
    Focus(L1);

    Close(R2); // For example from the taskbar, so L1 keeps the focus.
    EXPECT_EQ(Lit(), (Set{ L1, R1 }));
}

TEST_F(TwoScreens, TheLayerShortcutAddsTheFocusedWindowAndTakesItOutAgain)
{
    Focus(L1);
    Focus(R1); // Used in between, but on another screen.
    Focus(L2);

    ToggleLayer();
    EXPECT_EQ(Lit(), (Set{ L1, L2, R1 }));

    ToggleLayer();
    EXPECT_EQ(Lit(), (Set{ L2, R1 }));

    ToggleLayer();
    EXPECT_EQ(Lit(), (Set{ L1, L2, R1 }));
}

TEST_F(TwoScreens, TheLayerShortcutTakesAWindowOutEvenIfAnotherWasUsedInBetween)
{
    const HWND L3 = Window(13);
    screens_[L3] = left_;
    model_.AssignToNewLayer(L3);

    PutInLayerOf(L2, L1);
    Focus(L1);
    Focus(L3);
    Focus(L2);

    ToggleLayer();
    EXPECT_EQ(Lit(), (Set{ L2, R1 }));
    EXPECT_NE(model_.LayerOf(L2), model_.LayerOf(L3));
}

TEST_F(TwoScreens, TheLayerShortcutIgnoresWindowsOfTheLayerOnAnotherScreen)
{
    PutInLayerOf(L2, R1);
    Focus(L1);
    Focus(L2);

    ToggleLayer();
    EXPECT_EQ(model_.LayerOf(L2), model_.LayerOf(L1));
}

TEST_F(TwoScreens, TheLayerShortcutDoesNothingWithoutAFocusedWindowOrAnotherOneOnItsScreen)
{
    const auto before = model_.Layers();

    ToggleLayer();
    EXPECT_EQ(model_.Layers(), before);

    Close(L2);
    Focus(L1);
    const auto without_l2 = model_.Layers();

    ToggleLayer();
    EXPECT_EQ(model_.Layers(), without_l2);
}

TEST_F(TwoScreens, FindsTheLastUsedWindowOfEachScreen)
{
    Focus(R1);
    Focus(L1);
    Focus(L2);

    const auto screen_of = [this](HWND hwnd) { return screens_.at(hwnd); };
    EXPECT_EQ(FindLastUsedWindow(used_, screen_of, left_), L2);
    EXPECT_EQ(FindLastUsedWindow(used_, screen_of, right_), R1);
    EXPECT_EQ(FindLastUsedWindow({}, screen_of, right_), nullptr);
}
