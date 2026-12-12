#include "SettingsUI.h"

#include "BoxWindows.h"
#include "CameraOverride.h"
#include "CharacterScreen.h"
#include "Grid.h"
#include "Equipment.h"
#include "GridIcons.h"
#include "Icons.h"
#include "Settings.h"

namespace ECM::SettingsUI
{
	namespace
	{
		bool Check(const char* a_label, bool& a_value, const char* a_help)
		{
			const bool changed = FUCK::Checkbox(a_label, &a_value);
			FUCK::SetTooltip(a_help);
			if (changed) {
				Settings::Save();
			}
			return changed;
		}

		bool Slider(const char* a_label, float& a_value, float a_min, float a_max, const char* a_format, const char* a_help)
		{
			const bool changed = FUCK::SliderFloat(a_label, &a_value, a_min, a_max, a_format);
			FUCK::SetTooltip(a_help);
			if (FUCK::IsItemDeactivatedAfterEdit()) {
				Settings::Save();
			}
			return changed;
		}

		void DrawGeneral()
		{
			auto& v = Settings::values;
			FUCK::SeparatorText("General");
			Check("Enable", v.enabled, "Turns the character screen on or off.");
			Check("Open on the character screen", v.openOnCharacter,
				"The inventory opens on the character screen. Off: it opens on the item list, and the hotkey switches over.");
			FUCK::DrawManagedHotkey("Switch screen / item list", Settings::toggleKey);
			FUCK::SetTooltip("Switches between the character screen and the item list while the inventory is open.");
		}

		void DrawCamera()
		{
			auto& v      = Settings::values;
			auto* camera = CameraOverride::GetSingleton();
			FUCK::SeparatorText("Camera");
			if (Check("Centre the character", v.centreCamera,
					"Frames the whole body dead centre while the character screen shows, taking over from Show Player In Inventory's "
					"camera and handing it back after.")) {
				camera->RequestFraming();
			}
			FUCK::BeginDisabled(!v.centreCamera);
			if (Slider("Zoom", v.zoom, Settings::ZOOM_MIN, Settings::ZOOM_MAX, "%.2f",
					"How much of the screen's height the character fills. The whole body stays in view at any setting.")) {
				camera->RequestFraming();
			}
			if (Slider("Horizontal position", v.cameraX, -1.0f, 1.0f, "%.2f", "Where the character stands across the screen. 0 is dead centre.")) {
				camera->RequestFraming();
			}
			if (Slider("Vertical position", v.cameraY, -1.0f, 1.0f, "%.2f", "Where the character stands up the screen. 0 is dead centre.")) {
				camera->RequestFraming();
			}
			Check("Mouse wheel zooms", v.wheelZoom, "The mouse wheel zooms in and out while the character screen shows.");
			if (FUCK::Button("Reset camera")) {
				Settings::ResetCamera();
				camera->RequestFraming();
			}
			FUCK::EndDisabled();
		}

		void DrawLayout()
		{
			auto& v = Settings::values;
			FUCK::SeparatorText("Boxes");
			bool editing = Settings::editLayout.load();
			if (FUCK::Checkbox("Edit layout (drag boxes)", &editing)) {
				Settings::editLayout = editing;
				logger::info("[Layout] edit mode {}", editing ? "on" : "off");
			}
			FUCK::SetTooltip("While on, drag any box to move it on its own. Open the inventory to see them.");

			Slider("Box size", v.boxSize, 24.0f, 200.0f, "%.0f", "Each box's width and height, on a 1280x720 screen. Scales with your resolution.");
			Slider("Gap between boxes", v.boxGap, 0.0f, 120.0f, "%.0f", "Space between boxes in a column.");
			Slider("Left column", v.leftColumnX, -640.0f, 0.0f, "%.0f", "How far left of the centre the weapons column sits.");
			Slider("Right column", v.rightColumnX, 0.0f, 640.0f, "%.0f", "How far right of the centre the armour column sits.");
			Slider("Columns up/down", v.columnY, -300.0f, 300.0f, "%.0f", "Moves both columns up (negative) or down (positive).");
			Slider("Box opacity", v.boxOpacity, 0.0f, 1.0f, "%.2f", "How dark the box backgrounds are.");
			Check("Show slot names", v.showLabels, "Shows each slot's name inside its box.");
			Check("Show item counts", v.showCounts, "The small squares beside each box: one lit square for each other item you could put in that slot.");

			FUCK::SeparatorText("Grid");
			FUCK::SliderInt("Grid columns", &v.gridColumns, 1, 10);
			FUCK::SetTooltip("How many items across the hover grid shows.");
			if (FUCK::IsItemDeactivatedAfterEdit()) {
				Settings::Save();
			}
			FUCK::SliderInt("Grid rows", &v.gridRows, 1, 10);
			FUCK::SetTooltip("How many rows show before the grid scrolls. Scroll with the mouse wheel over it.");
			if (FUCK::IsItemDeactivatedAfterEdit()) {
				Settings::Save();
			}
			Slider("Grid cell size", v.gridCellScale, 0.4f, 2.0f, "%.2f", "A grid cell's size against a box's.");

			FUCK::SeparatorText("Item pictures");
			if (Check("Show item pictures", v.showIcons, "Shows each item's picture in its box and grid cell. Things with no picture keep their names.")) {
				Equipment::RequestScan();
			}

			static const char* const sources[] = { "Icon pack and Grid Inventory", "FLICK 3D render" };
			if (FUCK::Combo("Picture source", &v.iconSource, sources, 2)) {
				Settings::Save();
				Icons::ClearCache();
				Equipment::RequestScan();
				logger::info("[Icons] source set to {}", sources[std::clamp(v.iconSource, 0, 1)]);
			}
			FUCK::SetTooltip("Icon pack and Grid Inventory: the pictures that come with this mod, plus any your own Grid Inventory icon file "
							 "has (Precache All in Grid Inventory). FLICK 3D render: each item's model photographed by this mod.");

			if (v.iconSource == 0) {
				const auto pak = GridIcons::GetInfo();
				if (!pak.scanned) {
					FUCK::TextDisabled("%s", "The pictures are looked for when the inventory first opens.");
				} else {
					FUCK::Text("Icon pack: %d pictures", static_cast<int>(pak.pack));
					if (pak.found) {
						FUCK::Text("Your Grid Inventory icon file: %d pictures", static_cast<int>(pak.slots));
					} else {
						FUCK::TextDisabled("%s", "No Grid Inventory icon file (optional: it adds pictures for modded items)");
					}
				}
				if (Check("Render what has no picture", v.renderMissing,
						"Items with no picture in the icon pack or Grid Inventory's file are photographed by FLICK instead. Off: they show their name.")) {
					Icons::ClearCache();
					Equipment::RequestScan();
				}
			}

			FUCK::BeginDisabled(v.iconSource == 0 && !v.renderMissing);
			Slider("Picture turn", v.iconYaw, -180.0f, 180.0f, "%.0f deg",
				"Turns every picture left or right, on top of the angle the game's own inventory preview uses. Pictures render again at the new angle.");
			if (FUCK::IsItemDeactivatedAfterEdit()) {
				Icons::ClearCache();
			}
			Slider("Picture tilt", v.iconPitch, -90.0f, 90.0f, "%.0f deg", "Tilts every picture up or down. Pictures render again at the new angle.");
			if (FUCK::IsItemDeactivatedAfterEdit()) {
				Icons::ClearCache();
			}
			FUCK::EndDisabled();
			if (FUCK::Button("Make pictures again")) {
				Icons::ClearCache();
				Equipment::RequestScan();
			}
			FUCK::SetTooltip("Deletes this mod's saved pictures and reads Grid Inventory's icon file again, e.g. after Grid Inventory made new icons.");
			if (FUCK::Button("Reset layout")) {
				Settings::ResetLayout();
				logger::info("[Layout] reset");
			}
		}

		void DrawDiagnostics()
		{
			if (!FUCK::CollapsingHeader("Diagnostics")) {
				return;
			}
			auto*       screen = CharacterScreen::GetSingleton();
			auto*       camera = CameraOverride::GetSingleton();
			const auto  state  = camera->GetState();
			const char* reason = camera->Reason();

			FUCK::Text("Plugin version: %s", Version::NAME.data());
			FUCK::Text("Show Player In Inventory: %s", GetModuleHandleW(L"ShowPlayerInInventory.dll") ? "loaded" : "NOT loaded");
			FUCK::Text("Menu Studio: %s", GetModuleHandleW(L"MenuStudio.dll") ? "loaded" : "not loaded");
			FUCK::Text("Inventory open: %s", screen->InventoryOpen() ? "yes" : "no");
			FUCK::Text("Showing: %s", screen->Showing() ? "character screen" : "item list");
			FUCK::Text("Item list found at: %s", screen->ListPath());
			FUCK::Text("Camera: %s", CameraOverride::StateName(state));
			if (reason && *reason) {
				FUCK::TextWrapped("Why: %s", reason);
			}
			FUCK::Text("Cursor over a box or the grid: %s", BoxWindows::AnyHovered() ? "yes" : "no");
			FUCK::Text("Grid open for box: %d", Grid::OpenBox());
			const auto pak = GridIcons::GetInfo();
			FUCK::Text("Grid Inventory icon file: %s, %d pictures, %d items, %d skipped (10-bit)",
				!pak.scanned ? "not read yet" : (pak.found ? "found" : "not found"), static_cast<int>(pak.records), static_cast<int>(pak.slots),
				static_cast<int>(pak.skipped));
			FUCK::Text("Icon pack: %d pictures", static_cast<int>(pak.pack));

			FUCK::SeparatorText("Make the icon pack (for the mod's author)");
			FUCK::TextWrapped("%s", "Turns Grid Inventory's icon file into the icon pack that ships with this mod: base game, DLC and "
									"Creation Club weapons, armour, torches and spells, 128 px PNGs, written to "
									"Data/SKSE/Plugins/EnhancedCharacterMenu/IconPack.");
			const auto exp = GridIcons::GetExportStatus();
			FUCK::BeginDisabled(exp.running);
			if (FUCK::Button("Make icon pack")) {
				GridIcons::StartExport();
			}
			FUCK::EndDisabled();
			if (exp.running) {
				FUCK::Text("Working: %d of %d written", exp.written + exp.missing, exp.total);
			} else if (exp.done) {
				FUCK::TextWrapped("%s", exp.message.c_str());
				if (exp.sexSpecific > 0) {
					FUCK::TextWrapped("%d armours were left out because their picture depends on the wearer's sex.", exp.sexSpecific);
				}
			}
			const auto icons = Icons::GetStats();
			FUCK::Text("Pictures: %d ready, %d in progress, %d failed", static_cast<int>(icons.ready), static_cast<int>(icons.working),
				static_cast<int>(icons.failed));
			if (!icons.lastError.empty()) {
				FUCK::TextWrapped("Last picture problem: %s", icons.lastError.c_str());
			}
			FUCK::TextDisabled("%s", "The same details are written to EnhancedCharacterMenu.log in the SKSE log folder.");
		}

		void DrawPage()
		{
			DrawGeneral();
			DrawCamera();
			DrawLayout();
			DrawDiagnostics();
		}

		class SettingsTool final : public FUCK::ITool
		{
		public:
			const char* Name() const override { return "Enhanced Character Menu"; }
			void        Draw() override { DrawPage(); }

			// FLICK hands every tool the game's input, on the main thread
			bool OnAsyncInput(const void* a_event) override
			{
				auto& key = Settings::toggleKey;
				if (key.isBinding) {
					if (FUCK::UpdateManagedHotkey(a_event, key)) {
						Settings::SaveKeys();
						logger::info("Toggle key bound to 0x{:X}", key.kKey);
						return true;
					}
					return false;
				}

				auto* screen = CharacterScreen::GetSingleton();
				if (!Settings::values.enabled || !screen->InventoryOpen() || FUCK::IsMenuOpen()) {
					return false;
				}

				if (FUCK::ProcessManagedHotkey(a_event, key)) {
					screen->Toggle();
					return true;
				}

				if (screen->Showing() && Settings::values.centreCamera && Settings::values.wheelZoom && !BoxWindows::AnyHovered()) {
					if (FUCK::IsInputPressed(a_event, FUCK::Keys::kMouse_WheelUp)) {
						screen->Zoom(+1);
						return true;
					}
					if (FUCK::IsInputPressed(a_event, FUCK::Keys::kMouse_WheelDown)) {
						screen->Zoom(-1);
						return true;
					}
				}
				return false;
			}

			void OnClose() override { FUCK::AbortManagedHotkey(Settings::toggleKey); }
		};

		SettingsTool g_tool;
	}

	bool Register()
	{
		if (!FUCK::Connect("EnhancedCharacterMenu")) {
			logger::error("Couldn't connect to FLICK. Is FLICK installed and up to date? The character screen is off.");
			return false;
		}
		FUCK::RegisterTool(&g_tool);
		logger::info("Connected to FLICK and registered the settings page");
		return true;
	}
}
