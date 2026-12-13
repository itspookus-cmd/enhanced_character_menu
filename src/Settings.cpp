#include "Settings.h"

namespace ECM::Settings
{
	namespace
	{
		constexpr int  VERSION = 1;
		constexpr auto SECTION = "General";
		constexpr auto LAYOUT  = "Layout";
		constexpr auto POSES   = "Pictures";

		// DirectInput scan code for G
		constexpr std::uint32_t KEY_G = 0x22;

		const FUCK::INI::Fields<Values> FIELDS{ SECTION, {
			{ "bEnabled",         &Values::enabled },
			{ "bOpenOnCharacter", &Values::openOnCharacter },
			{ "bCentreCamera",    &Values::centreCamera },
			{ "fZoom",            &Values::zoom },
			{ "fCameraX",         &Values::cameraX },
			{ "fCameraY",         &Values::cameraY },
			{ "bWheelZoom",       &Values::wheelZoom },
			{ "fBoxSize",         &Values::boxSize },
			{ "fBoxGap",          &Values::boxGap },
			{ "fLeftColumnX",     &Values::leftColumnX },
			{ "fRightColumnX",    &Values::rightColumnX },
			{ "fColumnY",         &Values::columnY },
			{ "fBoxOpacity",      &Values::boxOpacity },
			{ "bShowLabels",      &Values::showLabels },
			{ "bShowCounts",      &Values::showCounts },
			{ "iGridColumns",     &Values::gridColumns },
			{ "iGridRows",        &Values::gridRows },
			{ "fGridCellScale",   &Values::gridCellScale },
			{ "bShowIcons",       &Values::showIcons },
			{ "iVersion",         &Values::version },
		} };

		const FUCK::INI::Fields<FUCK::ManagedHotkey> KEY_FIELDS{ "Toggle", {
			{ "Key",    &FUCK::ManagedHotkey::kKey },
			{ "Mod1",   &FUCK::ManagedHotkey::kMod1 },
			{ "Mod2",   &FUCK::ManagedHotkey::kMod2 },
			{ "GPKey",  &FUCK::ManagedHotkey::gKey },
			{ "GPMod1", &FUCK::ManagedHotkey::gMod1 },
			{ "GPMod2", &FUCK::ManagedHotkey::gMod2 },
		} };

		std::string OffsetKey(std::size_t a_index, char a_axis)
		{
			return fmt::format("fBox{}{}", a_index, a_axis);
		}

		std::string PoseKey(std::size_t a_kind, const char* a_axis)
		{
			std::string name = POSE_NAMES[a_kind];
			std::erase(name, ' ');
			return fmt::format("f{}{}", name, a_axis);
		}

		void Clamp()
		{
			values.zoom       = std::clamp(values.zoom, ZOOM_MIN, ZOOM_MAX);
			values.cameraX    = std::clamp(values.cameraX, -1.0f, 1.0f);
			values.cameraY    = std::clamp(values.cameraY, -1.0f, 1.0f);
			values.boxSize    = std::clamp(values.boxSize, 24.0f, 200.0f);
			values.boxGap     = std::clamp(values.boxGap, 0.0f, 120.0f);
			values.boxOpacity = std::clamp(values.boxOpacity, 0.0f, 1.0f);
			values.gridColumns   = std::clamp(values.gridColumns, 1, 10);
			values.gridRows      = std::clamp(values.gridRows, 1, 10);
			values.gridCellScale = std::clamp(values.gridCellScale, 0.4f, 2.0f);
			for (auto& pose : poses) {
				pose.tilt = std::clamp(pose.tilt, -180.0f, 180.0f);
				pose.turn = std::clamp(pose.turn, -180.0f, 180.0f);
				pose.roll = std::clamp(pose.roll, -180.0f, 180.0f);
			}
		}
	}

	FUCK::ManagedHotkey DefaultToggleKey()
	{
		FUCK::ManagedHotkey key;
		key.kKey = KEY_G;
		return key;
	}

	void Load()
	{
		FUCK::PluginSettings ini;
		ini.Load([](CSimpleIniA& a_ini) {
			FIELDS.Load(a_ini, values);
			for (std::size_t i = 0; i < BOX_COUNT; ++i) {
				boxOffsets[i].x = FUCK::INI::LoadFloat(a_ini, LAYOUT, OffsetKey(i, 'X').c_str(), 0.0f);
				boxOffsets[i].y = FUCK::INI::LoadFloat(a_ini, LAYOUT, OffsetKey(i, 'Y').c_str(), 0.0f);
			}
			for (std::size_t i = 0; i < POSE_KINDS; ++i) {
				poses[i].tilt = FUCK::INI::LoadFloat(a_ini, POSES, PoseKey(i, "Tilt").c_str(), 0.0f);
				poses[i].turn = FUCK::INI::LoadFloat(a_ini, POSES, PoseKey(i, "Turn").c_str(), 0.0f);
				poses[i].roll = FUCK::INI::LoadFloat(a_ini, POSES, PoseKey(i, "Roll").c_str(), 0.0f);
			}
		});

		const auto defaultKey = DefaultToggleKey();
		toggleKey = defaultKey;
		ini.LoadKeybinds([&](CSimpleIniA& a_ini) { KEY_FIELDS.Load(a_ini, toggleKey, defaultKey); });

		if (values.version != VERSION) {
			values.version = VERSION;
		}
		Clamp();

		logger::info("Settings loaded: enabled={} openOnCharacter={} centreCamera={} zoom={:.2f} box={:.0f} gap={:.0f} toggleKey=0x{:X}",
			values.enabled, values.openOnCharacter, values.centreCamera, values.zoom, values.boxSize, values.boxGap, toggleKey.kKey);
	}

	void Save()
	{
		Clamp();
		FUCK::PluginSettings{}.Save([](CSimpleIniA& a_ini) {
			FIELDS.Save(a_ini, values);
			for (std::size_t i = 0; i < BOX_COUNT; ++i) {
				FUCK::INI::SaveDouble(a_ini, LAYOUT, OffsetKey(i, 'X').c_str(), boxOffsets[i].x, 0.0, "%g");
				FUCK::INI::SaveDouble(a_ini, LAYOUT, OffsetKey(i, 'Y').c_str(), boxOffsets[i].y, 0.0, "%g");
			}
			for (std::size_t i = 0; i < POSE_KINDS; ++i) {
				FUCK::INI::SaveDouble(a_ini, POSES, PoseKey(i, "Tilt").c_str(), poses[i].tilt, 0.0, "%g");
				FUCK::INI::SaveDouble(a_ini, POSES, PoseKey(i, "Turn").c_str(), poses[i].turn, 0.0, "%g");
				FUCK::INI::SaveDouble(a_ini, POSES, PoseKey(i, "Roll").c_str(), poses[i].roll, 0.0, "%g");
			}
		});
	}

	void SaveKeys()
	{
		const auto defaultKey = DefaultToggleKey();
		FUCK::PluginSettings{}.SaveKeybinds([&](CSimpleIniA& a_ini) { KEY_FIELDS.Save(a_ini, toggleKey, defaultKey); });
	}

	void ResetLayout()
	{
		const Values defaults;
		values.boxSize      = defaults.boxSize;
		values.boxGap       = defaults.boxGap;
		values.leftColumnX  = defaults.leftColumnX;
		values.rightColumnX = defaults.rightColumnX;
		values.columnY      = defaults.columnY;
		values.boxOpacity   = defaults.boxOpacity;
		values.gridColumns   = defaults.gridColumns;
		values.gridRows      = defaults.gridRows;
		values.gridCellScale = defaults.gridCellScale;
		boxOffsets.fill(ImVec2{});
		Save();
	}

	void ResetCamera()
	{
		const Values defaults;
		values.zoom    = defaults.zoom;
		values.cameraX = defaults.cameraX;
		values.cameraY = defaults.cameraY;
		Save();
	}
}
