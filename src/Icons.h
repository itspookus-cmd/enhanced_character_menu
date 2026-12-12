#pragma once

#include "Settings.h"

// Item pictures, photographed by FLICK's model renderer at Grid Inventory's tuned angle for each item (see IconAngles.h), with a
// clear background for the tile's paper and wash to show through (see Skin.h). Each kind of item can be turned further in the
// settings.
//
// The PNGs are kept in Data/SKSE/Plugins/EnhancedCharacterMenu/Icons/, one per mesh, angle and kind.
// A picture key is "<kind>|<rx>,<ry>,<rz>,<zoom>|<mesh path>"; spells and shouts have no mesh, so no key, and keep their text.
namespace ECM::Icons
{
	// the mesh path an item's picture is made from, as stored on the form (under meshes\). empty for none. main thread
	[[nodiscard]] std::string ModelPath(RE::TESForm* a_form);

	// the picture key for a form. empty when there's no picture to be had. main thread
	[[nodiscard]] std::string KeyFor(RE::TESForm* a_form);

	// the picture for a key, once it's ready. nullptr until then, and for keys that can't be pictured. render thread
	[[nodiscard]] ImTextureID Get(const std::string& a_key);

	// loads and photographs what's wanted. main thread, once a frame while the inventory is open
	void Tick();

	// forgets and deletes the pictures, so they're all made afresh. a_kind: only that kind's, or all. any thread
	void ClearCache(int a_kind = -1);

	struct Stats
	{
		std::size_t ready   = 0;
		std::size_t working = 0;
		std::size_t failed  = 0;
		std::string lastError;
	};
	[[nodiscard]] Stats GetStats();
}
