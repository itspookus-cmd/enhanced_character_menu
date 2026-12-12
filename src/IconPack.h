#pragma once

// Item pictures from an icon pack: image files under Data/Magelight/EnhancedCharacterMenu/icons/, shown by the page.
//
// For each item the first file that exists is used:
//   icons/<plugin>/<local form ID>.png      one item: icons/Skyrim.esm/012EB7.png (Iron Sword)
//   icons/types/<category>.png              every item of a kind: icons/types/weap_sword.png, icons/types/armor_head.png
// .png, .jpg and .webp are all looked for. Form IDs are the six hex digits without the plugin's load order (three for a
// light plugin), as xEdit and the console show them; any case. "Write the icon list" in the settings writes every
// item's expected file name to icon-list.csv.
namespace ECM::IconPack
{
	inline constexpr const char* ROOT = "Data/Magelight/EnhancedCharacterMenu";

	// lists the pack's files. on each inventory open, so new files show without a restart. main thread
	void Rescan();

	// the picture for an item, as a path from the mod's folder ("icons/Skyrim.esm/012EB7.png"); empty when the pack has none.
	// main thread
	[[nodiscard]] std::string PathFor(RE::TESForm* a_form);

	// the file an item's own picture would have, from the mod's folder
	[[nodiscard]] std::string OwnPath(RE::TESForm* a_form);

	// every weapon, armour, torch, spell, power and shout in the load order, with the file its picture would be, to
	// Data/Magelight/EnhancedCharacterMenu/icon-list.csv. main thread. returns how many lines, or -1 on failure
	int WriteList();

	[[nodiscard]] std::size_t FileCount();
}
