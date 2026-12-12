#pragma once

// Item pictures. Each item's ground mesh is loaded, turned to the angle the game's own inventory preview uses (the
// mesh's BSInvMarker), and photographed by FLICK's model renderer to a transparent PNG. The PNGs are kept on disk, one
// per mesh and angle, so each is only rendered once:
//   Data/SKSE/Plugins/EnhancedCharacterMenu/Icons/
//
// Things with no mesh (spells, powers, shouts) have no picture and keep their text.
namespace ECM::Icons
{
	// loads and photographs what's on screen: at most two new meshes per call. called once per frame on the main thread
	// by CharacterScreen::FrameTick(), which keeps running while the inventory's own update is stopped under a FLICK window
	void Tick();

	// the mesh path an item's picture is made from, as stored on the form (under meshes\). empty for none. main thread
	[[nodiscard]] std::string ModelPath(RE::TESForm* a_form);

	// the picture for a mesh, once it's ready. nullptr until then, and for meshes that can't be pictured. render thread
	[[nodiscard]] ImTextureID Get(const std::string& a_model);

	// deletes every saved picture, so they're all rendered again, e.g. after changing the angle. any thread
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
