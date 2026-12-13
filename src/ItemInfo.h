#pragma once

// What the tiles and the hover card say about an item, in Destiny's terms: a tier (the tile's colour), a type line
// ("Legendary War Axe"), stats, enchantment effects and the item's own description.
//
// Skyrim has no rarity, so the tier is made up from the item:
//   Exotic     Daedric artifacts; shouts; master spells
//   Legendary  daedric and dragon materials; powers; expert spells
//   Rare       ebony, glass, stalhrim, Nordic, Blades; adept spells
//   Uncommon   orcish, dwarven, elven, scaled, falmer, silver and the like; apprentice spells
//   Common     everything else; novice spells
// An enchanted item goes up one tier, to Legendary at most. Materials are read from the item's keywords by name, so
// mods that reuse the game's material keywords are tiered too.
namespace ECM::ItemInfo
{
	enum class Tier : std::uint8_t
	{
		kCommon,
		kUncommon,
		kRare,
		kLegendary,
		kExotic
	};

	[[nodiscard]] const char* TierName(Tier a_tier);

	// Destiny's own tier colours
	[[nodiscard]] ImU32 TierColour(Tier a_tier, float a_alpha = 1.0f);

	// main thread. a_list: the inventory copy's extra data, for its enchantment, or nullptr
	[[nodiscard]] Tier TierOf(RE::TESForm* a_form, RE::ExtraDataList* a_list = nullptr);

	// "War Axe", "Heavy Helmet", "Destruction Spell", "Shout"... main thread
	[[nodiscard]] std::string TypeName(RE::TESForm* a_form);

	struct Card
	{
		RE::FormID                                       formID    = 0;
		std::int32_t                                     listIndex = -1;
		std::string                                      name;
		std::string                                      icon;  // picture key, see Icons.h
		Tier                                             tier = Tier::kCommon;
		std::string                                      type;
		std::vector<std::pair<std::string, std::string>> stats;    // label, value
		std::vector<std::string>                         effects;  // enchantment or spell effects, as the game words them
		std::string                                      description;
	};

	// asks for the card of one item. render thread, every frame it's hovered
	void RequestCard(RE::FormID a_formID, std::int32_t a_listIndex, const std::string& a_name, const std::string& a_icon);

	// builds the requested card when the request changes. main thread
	void Tick();

	// draws the card as a tooltip when it's for this item, else a plain one with the name. render thread.
	// a_anchor: the point on screen it hangs from, its middle height; a_pivotX 0 puts the card to the right of it, 1 to the left
	void DrawCard(RE::FormID a_formID, std::int32_t a_listIndex, const std::string& a_name, const std::string& a_hint, ImVec2 a_anchor,
		float a_pivotX);
}
