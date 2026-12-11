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

	struct SlotState
	{
		std::string  name;               // what's equipped, empty for nothing
		RE::FormID   formID    = 0;
		bool         available = true;   // false for a slot the game doesn't have, e.g. a second ring in vanilla
		std::string  note;               // why it's unavailable, or extra detail for the tooltip
	};

	using Snapshot = std::array<SlotState, Settings::BOX_COUNT>;

	// reads what the player has equipped. main thread only
	void Refresh();

	// the last Refresh(), for drawing on the render thread
	[[nodiscard]] Snapshot Get();
}
