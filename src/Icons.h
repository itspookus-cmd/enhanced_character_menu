#pragma once

#include "Settings.h"

// Item pictures, photographed by FLICK's model renderer in the style of Destiny's item tiles:
//
//  - Weapons, bows and torches lie on the diagonal, grip at the bottom left and tip at the top right.
//  - Armour and jewellery stand upright, broad side to the camera.
//
// The pose comes from the mesh itself: its vertices give its long, middle and thin axes (principal axes), and the mesh's
// origin, where a weapon is held, tells the grip end from the tip. Each kind of item can be turned further in the settings.
// The background is left clear; the tile behind it is coloured by the item's tier (see ItemInfo.h).
//
// The PNGs are kept in Data/SKSE/Plugins/EnhancedCharacterMenu/Icons/, one per mesh, kind and angle.
// A picture key is "<kind>|<mesh path>"; spells and shouts have no mesh, so no key, and keep their text.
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
