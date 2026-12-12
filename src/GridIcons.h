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
//
// The icon pack: the pictures that ship with this mod, so players don't need Grid Inventory. One PNG per mesh slot,
// <slot as 8 hex digits>.png, at most PACK_PIXELS a side, in PACK_DIR. Made in-game by StartExport() from a pak that
// Grid Inventory has filled (Precache All), keeping only base game, DLC and Creation Club items of the kinds the boxes
// show. A player's own Grid Inventory pak, when there is one, is looked at first.
namespace ECM::GridIcons
{
	inline constexpr const char* PAK_PATH    = "Data/SKSE/Plugins/GridInventory_icons.pak";
	inline constexpr const char* PACK_DIR    = "Data/SKSE/Plugins/EnhancedCharacterMenu/IconPack";
	inline constexpr int         PACK_PIXELS = 128;

	// which mesh slot Grid Inventory files this item's icon under. 0 for things it doesn't picture (e.g. shouts).
	// main thread
	[[nodiscard]] std::uint32_t SlotFor(RE::TESForm* a_form);

	// reads the pak's index and lists the icon pack the first time it's called, and again after Rescan(). main thread
	void EnsureScanned();
	void Rescan();

	[[nodiscard]] bool Has(std::uint32_t a_slot);     // in the player's Grid Inventory pak
	[[nodiscard]] bool InPack(std::uint32_t a_slot);  // in the icon pack
	[[nodiscard]] std::string PackPng(std::uint32_t a_slot);

	// writes a slot's picture out as a PNG. main thread
	bool ExtractPng(std::uint32_t a_slot, const std::string& a_path, std::string& a_error);

	struct Info
	{
		bool        scanned = false;
		bool        found   = false;
		std::size_t records = 0;
		std::size_t slots   = 0;
		std::size_t skipped = 0;  // 10-bit captures, which can't be used
		std::size_t pack    = 0;  // pictures in the icon pack
	};
	[[nodiscard]] Info GetInfo();

	// makes the icon pack from the player's Grid Inventory pak. Collects the items on the main thread (a one-shot SKSE
	// task), then writes the PNGs on a worker thread. any thread
	void StartExport();

	struct ExportStatus
	{
		bool          running = false;
		bool          done    = false;
		int           total   = 0;  // items' pictures wanted
		int           written = 0;
		int           missing = 0;  // not in Grid Inventory's pak
		int           sexSpecific = 0;  // armour whose picture depends on the wearer's sex: left out
		std::uint64_t bytes   = 0;
		std::string   message;
	};
	[[nodiscard]] ExportStatus GetExportStatus();
}
