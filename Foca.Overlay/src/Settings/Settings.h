#pragma once

#include <string>
#include <string_view>
#include <stdexcept>

#include <windows.h>

#include "nlohmann/json.hpp"

#include "Backdrop/Material.h"
#include "Theme/Mode.h"


namespace Foca::Backdrop
{
	NLOHMANN_JSON_SERIALIZE_ENUM(
		Material,
		{
			{Material::Acrylic, "acrylic"},
			{Material::DwmBlur, "dwmBlur"},
			{Material::Opaque,  "opaque"},
		})
}

namespace Foca::Theme
{
	NLOHMANN_JSON_SERIALIZE_ENUM(
		Mode,
		{
			{Mode::System, "system"},
			{Mode::Light,  "light"},
			{Mode::Dark,   "dark"},
		})
}


namespace Foca::Settings
{
	using json = nlohmann::json;

	struct OverlaySettings
	{
		Foca::Backdrop::Material backdropMaterial = Foca::Backdrop::Material::Opaque;

		int acrylicOpacity = 50;
		int overlayOpacity = 30;

		Foca::Theme::Mode theme = Foca::Theme::Mode::System;

		std::string darkModeColor = "#333333";
		std::string lightModeColor = "#000000";

		bool clickThrough = true;
	};

	struct Hotkey
	{
		bool ctrl{};
		bool shift{};
		bool alt{};
		bool win{};
		int key;
	};

	struct HotkeySettings
	{
		Hotkey quit = { true, false, true, false, 81 };
		Hotkey toggleOverlay = { true, false, true, false, 84 };
		Hotkey toggleClickThrough = { true, false, true, false, 75 };
	};

	struct SystemSettings
	{
		HotkeySettings hotkeys;

		std::string language = "en-US";

		Foca::Theme::Mode theme = Foca::Theme::Mode::System;

		bool launchOnStartup = false;
		bool autoCheckForUpdates = true;
		bool autoUpdate = true;
	};

	struct WindowSettings
	{
		int x = -1;
		int y = -1;
		int width = 1040;
		int height = 1280;
	};

	struct Settings
	{
		std::string version = "1.0.0";

		OverlaySettings overlay;
		SystemSettings system;
		WindowSettings window;
	};

	std::pair<UINT, UINT> ParseHotkeyWin(const Hotkey& hotkey);
	std::string GetHotkeyString(const Hotkey& hotkey);
	COLORREF ParseHexColor(std::string_view hex);

	void to_json(json& j, const Hotkey& h);
	void from_json(const json& j, Hotkey& h);

	void to_json(json& j, const HotkeySettings& h);
	void from_json(const json& j, HotkeySettings& h);

	void to_json(json& j, const SystemSettings& s);
	void from_json(const json& j, SystemSettings& s);

	void to_json(json& j, const WindowSettings& w);
	void from_json(const json& j, WindowSettings& w);

	void to_json(json& j, const OverlaySettings& s);
	void from_json(const json& j, OverlaySettings& s);

	void to_json(json& j, const Settings& s);
	void from_json(const json& j, Settings& s);

}