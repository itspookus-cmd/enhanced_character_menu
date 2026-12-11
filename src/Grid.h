#pragma once

// The hover grid: hovering a box opens a grid of everything that can go in that slot on the column's outer side, as in
// Destiny. It stays open while the cursor moves into it. Click to equip, right-click an equipped one to take it off.
namespace ECM::Grid
{
	// registers the grid's FLICK window. after FUCK::Connect()
	void Register();

	// a box is hovered this frame. render thread
	void OnBoxHovered(std::size_t a_index);

	// which box's grid is open, -1 for none. any thread
	[[nodiscard]] int OpenBox();

	// whether the cursor is over the open grid. any thread
	[[nodiscard]] bool Hovered();

	// the screen width the grid keeps clear beside each box, for the count squares
	[[nodiscard]] float CountAreaWidth(float a_boxPixels);
}
