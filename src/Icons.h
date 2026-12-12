#pragma once

// Item pictures, from one of two sources (Settings::values.iconSource):
//
//  - Grid Inventory's icon pak (default). Grid Inventory photographs items with the game's own inventory preview, so
//    the angles are right. Each picture is copied out of its pak to a PNG once. See GridIcons.h. Spells get pictures
//    too, from their menu display model.
//  - FLICK's model renderer. Each item's ground mesh is loaded, turned by its BSInvMarker, and photographed to a PNG.
//    Its angles came out wrong in testing (see docs/FINDINGS.md), so it's the fallback.
//
// The PNGs are kept in Data/SKSE/Plugins/EnhancedCharacterMenu/Icons/. Pictures are asked for by key: "gi:<slot>" for a
// Grid Inventory icon, a mesh path for a render. Things with no key keep their text.
namespace ECM::Icons
{
	// loads and photographs what's on screen: at most two new meshes per call. called once per frame on the main thread
	// by CharacterScreen::FrameTick(), which keeps running while the inventory's own update is stopped under a FLICK window
	void Tick();

	// the mesh path an item's picture is made from, as stored on the form (under meshes\). empty for none. main thread
	[[nodiscard]] std::string ModelPath(RE::TESForm* a_form);

	// the picture key for a form under the current source. empty when there's no picture to be had. main thread
	[[nodiscard]] std::string KeyFor(RE::TESForm* a_form);

	// the picture for a key, once it's ready. nullptr until then, and for keys that can't be pictured. render thread
	[[nodiscard]] ImTextureID Get(const std::string& a_key);

	// deletes every saved picture and reads Grid Inventory's pak again, so they're all made afresh, e.g. after changing
	// the angle or the source. any thread
	void ClearCache();

	struct Stats
	{
		std::size_t ready     = 0;
		std::size_t working   = 0;  // queued, loading or rendering
		std::size_t failed    = 0;
		std::string lastError;
	};
	[[nodiscard]] Stats GetStats();
}
