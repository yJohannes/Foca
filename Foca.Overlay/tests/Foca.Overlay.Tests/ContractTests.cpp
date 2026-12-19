#include "pch.h"

#include <gtest/gtest.h>

#include "Overlay/OverlayRpc.h"
#include "Settings/AppSettings.h"
#include "Settings/SettingsSync.h"
#include "Windowing/Policy/ZOrderPlanner.h"
#include "Contract.h"

using namespace Foca::Settings;
namespace Contract = Foca::Tests::Contract;

// Compares the overlay with the sample JSON that the GUI's tests read too. So if these and the
// GUI's tests pass, the two programs understand each other. The RPC methods are in OverlayTests.cpp.

namespace
{
    json ReadSettings(const char* name)
    {
        json settings = Contract::Read(name);

        // The overlay doesn't support this hotkey yet. Remove this line when it does.
        settings["system"]["hotkeys"].erase("toggle_click_through");

        return settings;
    }
}


TEST(Contract, DefaultSettingsMatch)
{
    SKIP_WITHOUT_CONTRACT();

    EXPECT_EQ(json(AppSettings{}), ReadSettings("settings.default.json"));
}

TEST(Contract, EverySettingIsRead)
{
    SKIP_WITHOUT_CONTRACT();

    const json custom = ReadSettings("settings.custom.json");

    EXPECT_EQ(json(custom.get<AppSettings>()), custom);
}

TEST(Contract, APatchCanChangeEverySetting)
{
    SKIP_WITHOUT_CONTRACT();

    const json patch = ReadSettings("settings.custom.json");

    AppSettings settings;
    SettingsSync::Apply(settings, SettingsSync::Parse(patch.dump()));

    // Patches don't change the version, and the overlay has no use for the position of the GUI's window.
    json expected = patch;
    expected["version"] = AppSettings{}.version;
    expected["window"] = AppSettings{}.window;

    EXPECT_EQ(json(settings), expected);
}

TEST(Contract, EveryOptionIsKnown)
{
    SKIP_WITHOUT_CONTRACT();

    const json options = Contract::Read("settings.options.json");

    // An unknown text is read as the first option, so check that it converts back.
    for (const json& material : options.at("backdrop_material"))
        EXPECT_EQ(json(material.get<Foca::Backdrop::Material>()), material);

    for (const json& theme : options.at("theme"))
        EXPECT_EQ(json(theme.get<Foca::Theme::Mode>()), theme);
}

TEST(Contract, LayersMatch)
{
    SKIP_WITHOUT_CONTRACT();

    const json rpc = Contract::Read("rpc.json");
    const auto hwnd = [](std::intptr_t value) { return reinterpret_cast<HWND>(value); };

    Foca::Windowing::LayersSnapshot snapshot;
    snapshot.layers_top_to_bottom = { { 7, { hwnd(10), hwnd(20) } }, { 8, { hwnd(30) } } };
    snapshot.focused_hwnd = hwnd(30);

    for (const json& request : rpc.at("requests"))
    {
        if (request.at("method") == "layers.get")
            EXPECT_EQ(Foca::Overlay::LayersToJson(snapshot, 5), request.at("result"));
    }

    EXPECT_EQ(Foca::Overlay::LayersToJson({}, 6), rpc.at("notifications").at(0).at("params").at(0));
}
