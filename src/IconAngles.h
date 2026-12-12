#pragma once

// The angle each item is photographed at, from Grid Inventory's tuned tables (skypia0147, GPL-3.0):
//
//   Data/SKSE/Plugins/EnhancedCharacterMenu/Angles/items.ini       one line per item: "Skyrim.esm|0x012EB7 = rx:-90, ry:180, ..."
//   Data/SKSE/Plugins/EnhancedCharacterMenu/Angles/categories.ini  one line per kind of item: "weap_sword = rx:-90, ..."
//
// A player's own Grid Inventory tables (Data/SKSE/Plugins/GridInventory_items.ini and _categories.ini), where there are any, are read
// after ours and win, so angles tuned in Grid Inventory's EDIT mode carry over.
//
// An item line may end in |F or |M: armour whose male and female ground models differ, for that body only.
// The angles are Euler XYZ degrees for the model's own rotation, as Grid Inventory sets them on the inventory preview's model.
// FLICK's camera looks at a model the way the inventory preview does (from +Y, screen right -X, up +Z), so they carry over as they are.
// scale is Grid Inventory's zoom on the picture: under 1 shows more round the item.
namespace ECM::IconAngles
{
	struct Angles
	{
		float       rx    = -90.0f;
		float       ry    = 0.0f;
		float       rz    = 0.0f;
		float       scale = 1.0f;
		std::string from;  // which line, for the log: the item key or the category
	};

	// reads the tables. after the game data has loaded
	void Load();

	// the angles for an item: its own line, else its category's. main thread
	[[nodiscard]] Angles For(RE::TESForm* a_form);

	// Grid Inventory's category for an item, e.g. "weap_sword", "armor_head"
	[[nodiscard]] const char* CategoryOf(RE::TESForm* a_form);

	[[nodiscard]] std::size_t ItemCount();
	[[nodiscard]] std::size_t CategoryCount();
}
