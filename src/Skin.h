#pragma once

// The tiles' look, Grid Inventory's ink skin (see dist/.../GridInventory-NOTICE.txt): parchment paper, a grey brush wash behind each
// item, an ink outline of what goes in an empty slot, a thin brown frame, and a small corner triangle in the item's tier colour.
// The images are in Data/SKSE/Plugins/EnhancedCharacterMenu/Skin/. Render thread.
namespace ECM::Skin
{
	enum class Outline : std::uint8_t
	{
		kAccessory,
		kWeapon,
		kShield,
		kRing,
		kHead,
		kBody,
		kHands,
		kFeet,
		kNecklace,
		kTotal
	};

	// a tile at a_min..a_max. a_seed picks its patch of paper and its wash, so neighbouring tiles differ
	void DrawPaper(ImVec2 a_min, ImVec2 a_max, std::uint32_t a_seed, float a_alpha = 1.0f);

	// the grey brush wash behind an item
	void DrawWash(ImVec2 a_min, ImVec2 a_max, std::uint32_t a_seed);

	// an empty slot's ink outline, fitted in the tile
	void DrawOutline(ImVec2 a_min, ImVec2 a_max, Outline a_outline, float a_alpha = 1.0f);

	// the frame round a tile. a_strong while hovered or selected
	void DrawFrame(ImVec2 a_min, ImVec2 a_max, bool a_strong, float a_scale);

	// the small triangle in the top right corner, in the tier's colour. nothing for Common
	void DrawTierCorner(ImVec2 a_min, ImVec2 a_max, std::uint8_t a_tier);

	// ink colours, for text on paper
	inline constexpr ImVec4 INK{ 0.20f, 0.16f, 0.12f, 1.0f };
	inline constexpr ImVec4 INK_FAINT{ 0.36f, 0.31f, 0.25f, 1.0f };

	// pushes the ink colours as ImGui's text colours; PopText() undoes it
	void PushText();
	void PopText();
}
