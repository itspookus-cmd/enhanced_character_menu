#pragma once

namespace ECM::BoxWindows
{
	// registers one FLICK window per equipment box. after FUCK::Connect()
	void Register();

	// whether the cursor is over any box, last frame. any thread
	[[nodiscard]] bool AnyHovered();

	// where a box sits on screen this frame, in pixels, from the layout settings
	struct Rect
	{
		ImVec2 min;
		ImVec2 max;
	};
	[[nodiscard]] Rect BoxRect(std::size_t a_index);
}
