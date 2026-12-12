#pragma once

#include "Settings.h"

namespace ECM::Equipment
{
	enum class Slot : std::uint32_t
	{
		kPower,
		kRightHand,
		kLeftHand,
		kRing1,
		kRing2,
		kHead,
		kBody,
		kHands,
		kFeet,
		kNeck
	};

	struct SlotInfo
	{
		Slot        slot;
		const char* label;
		bool        leftColumn;
		int         row;  // 0 at the top of its column
	};

	// box order: the left column top to bottom, then the right
	inline constexpr std::array<SlotInfo, Settings::BOX_COUNT> SLOTS{ {
		{ Slot::kPower,     "Power",      true,  0 },
		{ Slot::kRightHand, "Right Hand", true,  1 },
		{ Slot::kLeftHand,  "Left Hand",  true,  2 },
		{ Slot::kRing1,     "Ring",       true,  3 },
		{ Slot::kRing2,     "Ring 2",     true,  4 },
		{ Slot::kHead,      "Head",       false, 0 },
		{ Slot::kBody,      "Body",       false, 1 },
		{ Slot::kHands,     "Hands",      false, 2 },
		{ Slot::kFeet,      "Feet",       false, 3 },
		{ Slot::kNeck,      "Neck",       false, 4 },
	} };

	inline constexpr int ROWS = 5;

	enum class Kind : std::uint8_t
	{
		kItem,   // something in the inventory
		kSpell,  // a known spell or power
		kShout
	};

	// one thing that can go in a slot: an inventory stack (or one tempered/enchanted copy of it), a spell, a power or a shout
	struct Candidate
	{
		RE::FormID   formID    = 0;
		std::string  name;
		std::int32_t count     = 1;
		std::int32_t listIndex = -1;  // which of the inventory entry's extra lists, -1 for the plain stack
		Kind         kind      = Kind::kItem;
		bool         equipped  = false;
		std::string  icon;                // its picture's key (see Icons.h), empty for none
		std::uint8_t tier      = 0;       // ItemInfo::Tier, the tile's colour
	};

	struct SlotState
	{
		std::string            name;               // what's equipped, empty for nothing
		RE::FormID             formID    = 0;
		std::string            icon;               // the equipped item's picture key (see Icons.h)
		std::uint8_t           tier      = 0;      // ItemInfo::Tier of the equipped item
		std::int32_t           listIndex = -1;     // the equipped copy's extra list, for its card
		bool                   available = true;   // false for a slot the game doesn't have, e.g. a second ring in vanilla
		std::string            note;               // why it's unavailable, or extra detail for the tooltip
		std::vector<Candidate> candidates;         // everything that can go in this slot, equipped first

		[[nodiscard]] std::size_t Others() const
		{
			return static_cast<std::size_t>(std::ranges::count_if(candidates, [](const Candidate& a_c) { return !a_c.equipped; }));
		}
	};

	using Snapshot = std::array<SlotState, Settings::BOX_COUNT>;

	// reads what the player has equipped each call, and everything they could equip every so often or when asked.
	// main thread only
	void Refresh();

	// rescans the inventory on the next Refresh(). any thread
	void RequestScan();

	// the last Refresh(), for drawing on the render thread. cheap to call
	[[nodiscard]] std::shared_ptr<const Snapshot> Get();

	struct Request
	{
		std::size_t box = 0;
		Candidate   candidate;
		bool        unequip = false;
	};

	// asks for an equip or unequip from any thread. it's carried out on the main thread by ProcessRequests()
	void Queue(Request a_request);

	// carries out the queued requests. main thread only. returns whether anything was done
	bool ProcessRequests();
}
