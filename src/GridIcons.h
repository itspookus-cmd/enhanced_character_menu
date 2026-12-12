#pragma once

// Reads item icons out of Grid Inventory's icon pak.
//
// Grid Inventory (skypia0147, GPL-3.0) photographs each item with the game's own inventory preview and stores the
// pictures in one file, Data/SKSE/Plugins/GridInventory_icons.pak. We only read that file, never write it. Each record
// is keyed by a 64-bit number: the top half identifies the mesh (SlotFor, ported from Grid Inventory's ModelSlot32), the
// bottom half its per-item angle and light settings. We match on the top half alone and take the newest picture of it.
//
// Pak record layout (little-endian), from Grid Inventory's IconCache.cpp:
//   magic u32 | key u64 | w u32 | h u32 | fmt u32 | [rotation 9 x f32, FIC6/7/9 only] | len u32 | w*h*4 pixel bytes
namespace ECM::GridIcons
{
	inline constexpr const char* PAK_PATH = "Data/SKSE/Plugins/GridInventory_icons.pak";

	// which mesh slot Grid Inventory files this item's icon under. 0 for things it doesn't picture (e.g. shouts).
	// main thread
	[[nodiscard]] std::uint32_t SlotFor(RE::TESForm* a_form);

	// reads the pak's index the first time it's called, and again after Rescan(). main thread
	void EnsureScanned();
	void Rescan();

	[[nodiscard]] bool Has(std::uint32_t a_slot);

	// writes a slot's picture out as a PNG. main thread
	bool ExtractPng(std::uint32_t a_slot, const std::string& a_path, std::string& a_error);

	struct Info
	{
		bool        scanned = false;
		bool        found   = false;
		std::size_t records = 0;
		std::size_t slots   = 0;
		std::size_t skipped = 0;  // 10-bit captures, which can't be used
	};
	[[nodiscard]] Info GetInfo();
}
