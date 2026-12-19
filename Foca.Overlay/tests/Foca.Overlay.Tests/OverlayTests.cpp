#include "pch.h"

#include <memory>
#include <string>
#include <thread>

#include <gtest/gtest.h>

#include "Overlay/OverlayController.h"
#include "Overlay/OverlayRpc.h"
#include "Windowing/Policy/ZOrderPlanner.h"
#include "Windowing/Tracking/WindowManager.h"
#include "RpcClient.h"

using namespace Foca::Windowing;
using Foca::Overlay::LayersToJson;
using Foca::Tests::Client;
using Foca::Tests::Json;

namespace
{
    /// Leaves the windows on the desktop alone.
    class NoWindowSystem final : public IWindowSystem
    {
    public:
        std::vector<HWND> GetTopLevelWindowsTopToBottom() const override { return {}; }
        bool PlaceWindowAfter(HWND, HWND) override { return true; }
        void FocusWindow(HWND) override {}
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

        WindowManager window_manager_{ std::make_unique<NoWindowSystem>() };
        Foca::Overlay::OverlayController controller_{ window_manager_ };
        Foca::Overlay::OverlayRpc rpc_{ controller_, window_manager_, pipe_ };
    };

    Json LanguagePatch(const std::string& language)
    {
        return Json::parse(R"([ { "system": { "language": ")" + language + R"(" } } ])");
    }
}


TEST(LayersToJson, MatchesWhatTheGuiReads)
{
    const auto hwnd = [](std::intptr_t value) { return reinterpret_cast<HWND>(value); };

    LayersSnapshot snapshot;
    snapshot.layers_top_to_bottom = { { 7, { hwnd(10), hwnd(20) } }, { 8, { hwnd(30) } } };
    snapshot.focused_hwnd = hwnd(30);

    EXPECT_EQ(LayersToJson(snapshot, 5), Json::parse(R"({
        "rev": 5,
        "focused_window_hwnd": 30,
        "focused_layer_id": 8,
        "layers": [ { "id": 7, "windows": [ 10, 20 ] }, { "id": 8, "windows": [ 30 ] } ]
    })"));
}

TEST(LayersToJson, NoWindowsOpen)
{
    EXPECT_EQ(LayersToJson({}, 1), Json::parse(
        R"({ "rev": 1, "focused_window_hwnd": 0, "focused_layer_id": null, "layers": [] })"));
}


TEST_F(OverlayTest, SettingsFromTheGuiAreAppliedInOrder)
{
    int accepted = 0;

    RunWith([&](Client& gui)
    {
        for (int i = 1; i <= 200; ++i)
            accepted += gui.Call("settings.apply", LanguagePatch(std::to_string(i))).at("result") == true;
    });

    EXPECT_EQ(accepted, 200);
    EXPECT_EQ(controller_.GetSettings().system.language, "200");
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

TEST_F(OverlayTest, TheGuiCanCloseTheOverlay)
{
    RunWith([](Client& gui)
    {
        EXPECT_EQ(gui.Call("overlay.close").at("result"), true);
    });

    // The window is gone now, but the pipe still answers.
    Client gui(pipe_);
    EXPECT_EQ(gui.Call("overlay.close").at("result"), false);
    EXPECT_EQ(gui.Call("settings.apply", LanguagePatch("fi-FI")).at("result"), false);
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
