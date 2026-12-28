#include "pch.h"

#include <array>
#include <chrono>
#include <memory>
#include <set>
#include <string>
#include <thread>

#include <gtest/gtest.h>

#include "App/TrayTexts.h"
#include "Overlay/OverlayController.h"
#include "Overlay/OverlayRpc.h"
#include "Windowing/Tracking/WindowManager.h"
#include "Windowing/Win32/Win32WindowSystem.h"
#include "Contract.h"
#include "RpcClient.h"

using namespace Foca::Windowing;
using Foca::Tests::Client;
using Foca::Tests::Json;

namespace
{
    /// Leaves the windows on the desktop alone, and has the screens that a test asks for.
    class NoWindowSystem final : public IWindowSystem
    {
    public:
        explicit NoWindowSystem(const std::vector<Screen>& screens) : screens_(screens) {}

        std::vector<HWND> GetTopLevelWindowsTopToBottom() const override { return {}; }
        bool PlaceWindowAfter(HWND, HWND) override { return true; }
        void FocusWindow(HWND) override {}
        HWND GetWindowBelow(HWND, POINT) const override { return nullptr; }
        std::vector<Screen> GetScreens() const override { return screens_; }

        /// The tests put a second screen at 300. This doesn't use the list of screens, because
        /// it is called on the window event thread too.
        HMONITOR GetScreen(HWND hwnd) const override
        {
            RECT rect{};
            ::GetWindowRect(hwnd, &rect);
            return reinterpret_cast<HMONITOR>(std::intptr_t{ rect.left < 300 ? 1 : 2 });
        }

    private:
        const std::vector<Screen>& screens_;
    };

    /// The overlay as App puts it together, but invisible and on its own pipe.
    class OverlayTest : public testing::Test
    {
    protected:
        void SetUp() override
        {
            Foca::Settings::AppSettings settings;
            settings.overlay.overlay_opacity = 0;
            settings.system.hotkeys = { std::nullopt, std::nullopt };

            ASSERT_TRUE(controller_.Start(::GetModuleHandleW(nullptr), settings));
            ASSERT_TRUE(rpc_.Start());
        }

        void TearDown() override
        {
            controller_.Stop();
            rpc_.Stop();

            // Destroying the window leaves a quit message, which would end the next test's loop.
            MSG msg;
            while (::PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {}
        }

        /// Runs the message loop while `gui` talks to the overlay from another thread,
        /// then closes the overlay.
        template<typename Gui>
        void RunWith(Gui gui)
        {
            std::string error;

            std::thread thread([&]
            {
                try
                {
                    Client client(pipe_);
                    gui(client);
                }
                catch (const std::exception& e)
                {
                    error = e.what();
                }

                controller_.RequestClose();
            });

            MSG msg;
            while (::GetMessageW(&msg, nullptr, 0, 0) > 0)
                ::DispatchMessageW(&msg);

            thread.join();
            EXPECT_EQ(error, "");
        }

        // Not "Foca", so a running overlay isn't disturbed.
        const std::wstring pipe_ = L"Foca.Overlay.Tests.Overlay." + std::to_wstring(::GetCurrentProcessId());

        std::vector<Screen> screens_{ { "a", { 0, 0, 300, 200 } } };

        WindowManager window_manager_{ std::make_unique<NoWindowSystem>(screens_) };
        Foca::Overlay::OverlayController controller_{ window_manager_ };
        Foca::Overlay::OverlayRpc rpc_{ controller_, window_manager_, pipe_ };
    };

    const std::wstring overlay_class = L"Foca.Overlay.Class";
    const std::wstring control_class = L"Foca.Overlay.Control.Class";

    /// The ones this thread created, not those of an overlay that is running.
    std::vector<HWND> FindOwnWindows(const std::wstring& class_name)
    {
        struct Search { const std::wstring& class_name; std::vector<HWND> hwnds; };
        Search search{ class_name, {} };

        ::EnumThreadWindows(::GetCurrentThreadId(), [](HWND hwnd, LPARAM param) -> BOOL
        {
            wchar_t name[64]{};
            ::GetClassNameW(hwnd, name, static_cast<int>(std::size(name)));

            auto& search = *reinterpret_cast<Search*>(param);

            if (search.class_name == name)
                search.hwnds.push_back(hwnd);

            return TRUE;
        }, reinterpret_cast<LPARAM>(&search));

        return search.hwnds;
    }

    HWND FindOwnWindow(const std::wstring& class_name)
    {
        const auto hwnds = FindOwnWindows(class_name);
        return hwnds.empty() ? nullptr : hwnds.front();
    }

    using Bounds = std::set<std::array<LONG, 4>>;

    Bounds ToBounds(const std::vector<RECT>& rects)
    {
        Bounds bounds;

        for (const RECT& rect : rects)
            bounds.insert({ rect.left, rect.top, rect.right, rect.bottom });

        return bounds;
    }

    Bounds ToBounds(const std::vector<Screen>& screens)
    {
        std::vector<RECT> rects;

        for (const Screen& screen : screens)
            rects.push_back(screen.bounds);

        return ToBounds(rects);
    }

    /// Where the overlays are.
    Bounds GetOverlayBounds()
    {
        std::vector<RECT> rects;

        for (const HWND hwnd : FindOwnWindows(overlay_class))
            ::GetWindowRect(hwnd, &rects.emplace_back());

        return ToBounds(rects);
    }

    /// The overlay on the screen that starts at `left`.
    HWND FindOverlayAt(LONG left)
    {
        for (const HWND hwnd : FindOwnWindows(overlay_class))
        {
            RECT rect{};

            if (::GetWindowRect(hwnd, &rect) && rect.left == left)
                return hwnd;
        }

        return nullptr;
    }

    void ChangeScreens()
    {
        ::SendMessageW(FindOwnWindow(control_class), WM_DISPLAYCHANGE, 32, 0);
    }

    void WaitForFades()
    {
        const auto end = std::chrono::steady_clock::now() + Foca::Overlay::Fade::duration * 2;

        for (MSG msg; std::chrono::steady_clock::now() < end; ::Sleep(1))
        {
            while (::PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
                ::DispatchMessageW(&msg);
        }
    }

    Json ScreensPatch(const std::string& screen)
    {
        return Json::parse(R"([ { "overlay": { "undimmed_screens": [ ")" + screen + R"(" ] } } ])");
    }
}


TEST_F(OverlayTest, EveryMethodInTheContractWorks)
{
    const Json requests = Foca::Tests::Contract::Read("rpc.json").at("requests");

    RunWith([&](Client& gui)
    {
        for (const Json& request : requests)
        {
            const std::string method = request.at("method");
            const Json reply = gui.Call(method, request.at("params"));

            ASSERT_TRUE(reply.contains("result")) << method << ": " << reply.dump();

            // The layers depend on the open windows. Their format is tested in ContractTests.cpp.
            if (method != "layers.get")
                EXPECT_EQ(reply.at("result"), request.at("result")) << method;
        }
    });

    EXPECT_EQ(controller_.GetSettings().overlay.overlay_opacity, 7);
}

TEST_F(OverlayTest, SettingsFromTheGuiAreAppliedInOrder)
{
    int accepted = 0;

    RunWith([&](Client& gui)
    {
        for (int i = 1; i <= 200; ++i)
            accepted += gui.Call("settings.apply", ScreensPatch(std::to_string(i))).at("result") == true;
    });

    EXPECT_EQ(accepted, 200);
    EXPECT_EQ(controller_.GetSettings().overlay.undimmed_screens, std::vector<std::string>{ "200" });
}

TEST_F(OverlayTest, InvalidSettingsChangeNothing)
{
    const auto before = Json(controller_.GetSettings());

    RunWith([](Client& gui)
    {
        EXPECT_EQ(gui.Call("settings.apply").at("result"), false) << "There was no patch.";

        // Invalid values are skipped, so the rest of a patch would still be applied.
        gui.Call("settings.apply", Json::parse(R"([ "text" ])"));
        gui.Call("settings.apply", Json::parse(R"([ { "overlay": { "overlay_opacity": "text" } } ])"));
    });

    EXPECT_EQ(Json(controller_.GetSettings()), before);
}

TEST_F(OverlayTest, CoversTheWholeScreenAfterTheResolutionChanges)
{
    const HWND overlay = FindOwnWindow(overlay_class);
    ASSERT_NE(overlay, nullptr);
    EXPECT_EQ(GetOverlayBounds(), ToBounds(screens_));

    const HWND above = ::GetWindow(overlay, GW_HWNDPREV);

    screens_ = { { "a", { 0, 0, 400, 250 } } };
    ChangeScreens();

    EXPECT_EQ(GetOverlayBounds(), ToBounds(screens_));
    EXPECT_EQ(FindOwnWindow(overlay_class), overlay);
    EXPECT_EQ(::GetWindow(overlay, GW_HWNDPREV), above) << "It must stay below the focused layer.";
}

TEST_F(OverlayTest, EveryScreenHasAnOverlay)
{
    // Screens to the left of or above the main one have negative coordinates.
    screens_ = { { "a", { 0, 0, 300, 200 } }, { "b", { -250, -50, 0, 350 } }, { "c", { 300, 0, 500, 100 } } };
    ChangeScreens();

    EXPECT_EQ(FindOwnWindows(overlay_class).size(), 3u);
    EXPECT_EQ(GetOverlayBounds(), ToBounds(screens_));

    for (const HWND overlay : FindOwnWindows(overlay_class))
        EXPECT_TRUE(::GetWindowLongPtrW(overlay, GWL_EXSTYLE) & WS_EX_TRANSPARENT) << "The settings aren't applied.";
}

TEST_F(OverlayTest, DisconnectingAScreenDoesNotQuit)
{
    screens_ = { { "a", { 0, 0, 300, 200 } }, { "b", { 300, 0, 500, 100 } } };
    ChangeScreens();

    screens_ = { { "b", { 0, 0, 500, 100 } } };
    ChangeScreens();
    EXPECT_EQ(FindOwnWindows(overlay_class).size(), 1u);
    EXPECT_EQ(GetOverlayBounds(), ToBounds(screens_));

    const auto before = ToBounds(screens_);
    screens_.clear();
    ChangeScreens();
    EXPECT_EQ(GetOverlayBounds(), before) << "There can be no screens for a moment.";

    MSG msg;
    EXPECT_FALSE(::PeekMessageW(&msg, nullptr, WM_QUIT, WM_QUIT, PM_NOREMOVE));
}

TEST_F(OverlayTest, OnlyTheChosenScreensAreDimmed)
{
    screens_ = { { "a", { 0, 0, 300, 200 } }, { "b", { 300, 0, 500, 100 } } };
    ChangeScreens();

    const auto set_undimmed = [this](const std::string& ids)
    {
        const std::string patch = R"({ "overlay": { "undimmed_screens": )" + ids + " } }";
        ASSERT_TRUE(controller_.QueueSettingsPatch(Json::parse(patch)));

        WaitForFades();
    };

    // An overlay also hides while no window is open, which here depends on the real desktop.
    const auto expect_dimmed = [this](HWND overlay)
    {
        EXPECT_EQ(::IsWindowVisible(overlay) != FALSE, window_manager_.HasOpenWindowOnScreenOf(overlay));
    };

    set_undimmed(R"([ "b", "not connected" ])");
    expect_dimmed(FindOverlayAt(0));
    EXPECT_FALSE(::IsWindowVisible(FindOverlayAt(300)));

    // The choice belongs to the screen, not to its place in the list.
    screens_ = { { "b", { 300, 0, 500, 100 } }, { "a", { 0, 0, 300, 200 } } };
    ChangeScreens();
    WaitForFades();
    expect_dimmed(FindOverlayAt(0));
    EXPECT_FALSE(::IsWindowVisible(FindOverlayAt(300)));

    // Ctrl+Shift+click is for the program on a screen that isn't dimmed.
    EXPECT_TRUE(controller_.IsEnabledOnScreenOf(FindOverlayAt(0)));
    EXPECT_FALSE(controller_.IsEnabledOnScreenOf(FindOverlayAt(300)));

    set_undimmed("[]");
    expect_dimmed(FindOverlayAt(0));
    expect_dimmed(FindOverlayAt(300));
    EXPECT_TRUE(controller_.IsEnabledOnScreenOf(FindOverlayAt(300)));
}

TEST(Screens, EachHasItsOwnId)
{
    const auto screens = Win32WindowSystem{}.GetScreens();
    std::set<std::string> ids;

    for (const Screen& screen : screens)
    {
        EXPECT_FALSE(screen.id.empty());
        ids.insert(screen.id);
    }

    EXPECT_EQ(ids.size(), screens.size());
}

// Ctrl+Shift+click needs this when the overlay doesn't let clicks through.
TEST(WindowSystem, FindsTheVisibleWindowBelowAnother)
{
    // Outside the screens, so the windows on the desktop don't matter.
    constexpr int left = -30000;

    const auto create = [](int x, DWORD ex_style = 0)
    {
        return ::CreateWindowExW(
            WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | ex_style, L"Static", L"Foca test", WS_POPUP,
            x, left, 10, 10, nullptr, nullptr, nullptr, nullptr);
    };

    const HWND top = create(left);
    const HWND hidden = create(left);
    const HWND click_through = create(left, WS_EX_TRANSPARENT | WS_EX_LAYERED);
    const HWND beside = create(left + 20);
    const HWND below = create(left);

    for (const HWND hwnd : { top, click_through, beside, below })
        ::ShowWindow(hwnd, SW_SHOWNA);

    HWND above = top;

    for (const HWND hwnd : { hidden, click_through, beside, below })
    {
        ::SetWindowPos(hwnd, above, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        above = hwnd;
    }

    const Win32WindowSystem windows;
    EXPECT_EQ(windows.GetWindowBelow(top, { left + 5, left + 5 }), below);
    EXPECT_EQ(windows.GetWindowBelow(below, { left + 5, left + 5 }), nullptr);

    for (const HWND hwnd : { top, hidden, click_through, beside, below })
        ::DestroyWindow(hwnd);
}

TEST_F(OverlayTest, WindowsCannotMoveTheOverlay)
{
    ::SetWindowPos(FindOwnWindow(overlay_class), nullptr, 10, 20, 30, 40, SWP_NOZORDER | SWP_NOACTIVATE);

    EXPECT_EQ(GetOverlayBounds(), ToBounds(screens_));
}

TEST_F(OverlayTest, TheGuiCanCloseTheOverlay)
{
    RunWith([](Client& gui)
    {
        EXPECT_EQ(gui.Call("overlay.close").at("result"), true);
    });

    // The window is gone now, but the pipe still answers.
    Client gui(pipe_);
    EXPECT_EQ(gui.Call("overlay.close").at("result"), false);
    EXPECT_EQ(gui.Call("settings.apply", ScreensPatch("a")).at("result"), false);
}

// Closing only one of the windows would leave Foca running without a way to see or quit it.
TEST_F(OverlayTest, AskingEitherWindowToCloseClosesBothAndQuits)
{
    screens_.push_back({ "b", { 300, 0, 500, 100 } });

    for (const auto& class_name : { overlay_class, control_class })
    {
        SCOPED_TRACE(testing::PrintToString(class_name));

        if (!FindOwnWindow(control_class))
            ASSERT_TRUE(controller_.Start(::GetModuleHandleW(nullptr), controller_.GetSettings()));

        ChangeScreens();
        ASSERT_EQ(FindOwnWindows(overlay_class).size(), 2u);

        const HWND window = FindOwnWindow(class_name);
        ASSERT_NE(window, nullptr);
        ::SendMessageW(window, WM_CLOSE, 0, 0);

        EXPECT_EQ(FindOwnWindow(overlay_class), nullptr);
        EXPECT_EQ(FindOwnWindow(control_class), nullptr);

        MSG msg;
        EXPECT_TRUE(::PeekMessageW(&msg, nullptr, WM_QUIT, WM_QUIT, PM_REMOVE)) << "The message loop goes on.";

        controller_.Stop();
    }
}

TEST_F(OverlayTest, TheQuitHotkeyClosesTheOverlay)
{
    const HWND control = FindOwnWindow(control_class);
    ASSERT_NE(control, nullptr);

    ::SendMessageW(control, WM_HOTKEY, 1, 0); // OverlayController's id for quitting

    EXPECT_EQ(FindOwnWindow(overlay_class), nullptr);

    MSG msg;
    EXPECT_TRUE(::PeekMessageW(&msg, nullptr, WM_QUIT, WM_QUIT, PM_REMOVE));
}

TEST_F(OverlayTest, TheGuiIsToldWhenFocaQuits)
{
    const Json expected = Foca::Tests::Contract::Read("rpc.json").at("notifications").at(1);

    rpc_.NotifyQuit(); // Nobody is connected, which must not matter.

    RunWith([&](Client& gui)
    {
        gui.Call("ping"); // The session has started once this returns.
        rpc_.NotifyQuit();

        // layers.changed can come first, if a window opens during the test.
        Json message;
        do message = gui.Receive();
        while (message.at("method") == "layers.changed");

        EXPECT_EQ(message.at("method"), expected.at("method"));
        EXPECT_EQ(message.at("params"), expected.at("params"));
    });
}

TEST_F(OverlayTest, TheTrayMenuFollowsTheLanguage)
{
    const auto settings_text = [this] { return Foca::GetTrayTexts(controller_.GetLanguage()).settings; };
    EXPECT_EQ(settings_text(), L"Settings");

    RunWith([](Client& gui)
    {
        gui.Call("settings.apply", Json::parse(R"([ { "system": { "language": "fi-FI" } } ])"));
    });

    EXPECT_EQ(settings_text(), L"Asetukset");
}

TEST_F(OverlayTest, TheGuiTurnsTheDimmingOnAndOffAndIsTold)
{
    const Json expected = Foca::Tests::Contract::Read("rpc.json").at("notifications").at(2);

    RunWith([&](Client& gui)
    {
        // Returns what dimming.changed said. It can arrive before the reply.
        const auto set = [&](bool on)
        {
            const Json call{ { "jsonrpc", "2.0" }, { "id", 1 }, { "method", "dimming.set" }, { "params", { on } } };
            gui.Send(Foca::Tests::Frame(call.dump()));

            bool replied = false;
            Json changed;

            while (!replied || changed.is_null())
            {
                const Json message = gui.Receive();

                if (message.contains("id"))
                    replied = true;
                else if (message.at("method") == expected.at("method"))
                    changed = message.at("params");
            }

            return changed;
        };

        EXPECT_EQ(gui.Call("dimming.get").at("result"), true);

        EXPECT_EQ(set(false), expected.at("params"));
        EXPECT_EQ(gui.Call("dimming.get").at("result"), false);
        EXPECT_EQ(set(true), Json::array({ true }));
    });
}

TEST_F(OverlayTest, NewLayerWithoutAWindowReturnsNull)
{
    RunWith([](Client& gui)
    {
        const auto reply = gui.Call("layers.new_layer", Json::parse("[ null ]"));
        ASSERT_TRUE(reply.contains("result"));
        EXPECT_TRUE(reply.at("result").is_null());
    });
}
