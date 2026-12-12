# Enhanced Character Menu

A Destiny-style character screen for Skyrim Special Edition and Anniversary Edition.
When the inventory opens, your character stands dead centre with their whole body in
view. Five equipment boxes sit on each side:

| Left: weapons & combat | Right: armour & wearables |
|---|---|
| Equipped power / shout | Head (helmet, hood, circlet) |
| Right hand | Body (cuirass, robes, clothing) |
| Left hand | Hands (gauntlets, gloves) |
| Ring 1 | Feet (boots, shoes) |
| Ring 2 | Neck (amulet, necklace) |

A hotkey switches between this screen and the normal item list. Box size, spacing and
position, plus the camera's zoom, can all be changed in-game.

See [ROADMAP.md](ROADMAP.md) for what's built and what's next.

## Requirements

* Skyrim SE 1.5.97 or AE 1.6.x (AE 1.7 is untested, VR is not supported)
* [SKSE64](https://skse.silverlock.org/)
* [Address Library for SKSE Plugins](https://www.nexusmods.com/skyrimspecialedition/mods/32444)
* [Show Player In Inventory](https://www.nexusmods.com/skyrimspecialedition/mods/178689): shows your character in the menu
* [FLICK](https://www.nexusmods.com/skyrimspecialedition/mods/181603): the UI framework the boxes and settings are drawn with
* Recommended: [Menu Studio](https://www.nexusmods.com/skyrimspecialedition/mods/185362) for a studio background and lighting

Not compatible with [Grid Inventory](https://www.nexusmods.com/skyrimspecialedition/mods/188733),
which replaces the inventory menu entirely.

## Item pictures from Grid Inventory

The boxes and grid show item pictures taken from [Grid Inventory](https://www.nexusmods.com/skyrimspecialedition/mods/188733)'s
icon file. Grid Inventory photographs each item with the game's own inventory preview, so the angles match the
normal inventory. It can't run alongside this mod (it replaces the inventory), so its icons are made once, then
Grid Inventory is switched off:

1. Turn this mod off and Grid Inventory on in your mod manager.
2. In game, open Grid Inventory's settings (F5) > Icons > **Precache All**, and wait for it to finish.
3. Quit. Grid Inventory has written `Data/SKSE/Plugins/GridInventory_icons.pak`
   (under MO2 it's in the **overwrite** folder: leave it there, or move it into a mod of its own).
4. Turn Grid Inventory off and this mod back on.

Items without a Grid Inventory icon show their name, or can be photographed by this mod instead
(*Render what Grid Inventory hasn't pictured*, in the settings). After Grid Inventory makes new icons,
press *Make pictures again*. Spells get pictures too; shouts keep their names.

## Using it

* Open the inventory. The character screen shows by default.
* **G** switches between the character screen and the item list (rebindable).
* **Mouse wheel** zooms the camera in and out while the character screen is showing.
* Settings are in FLICK's menu (F7 by default) under *Enhanced Character Menu*,
  including a layout edit mode where you drag the boxes into place.

## Building

Requirements: Visual Studio 2022 (Desktop development with C++), CMake 3.21+,
[vcpkg](https://github.com/microsoft/vcpkg) with `VCPKG_ROOT` set.

```
git clone --recurse-submodules https://github.com/itspookus-cmd/enhanced_character_menu.git
cd enhanced_character_menu
cmake --preset vs2022
cmake --build --preset vs2022
```

Every push is also built on GitHub Actions; the DLL is attached to each run as an
artifact laid out as `SKSE/Plugins/`, ready to install with a mod manager.

Set `-DMOD_ROOT=<your MO2 mod folder>` to have each build copied there.

## Credits

* **ItzIvy05**: [Show Player In Inventory](https://github.com/ItzIvy05/Show-Player-In-Inventory).
  This mod builds on its camera, and the build setup follows its layout.
* **Fuzzles**: [FLICK](https://github.com/Fuzzlesz/FUCK_API), the UI framework and camera API.
* **maartenharms**: [Menu Studio](https://github.com/maartenharms/menu-studio), the studio background.
* **skypia0147**: [Grid Inventory](https://github.com/skypia0147-dev/grid-inventory). Its item icons are
  read from its icon file, and the function that finds an item's icon (`ModelSlot32`) is ported from its
  source (GPL-3.0). Also its measured notes on backbuffer formats and icon capture.
* **alandtse** and the CommonLibSSE-NG contributors: [CommonLibVR (ng)](https://github.com/alandtse/CommonLibVR).
* The SKSE team.

Permission to build on these mods was given by their authors.

## License

[GPL-3.0](LICENSE), with the modding and linking exceptions in [EXCEPTIONS.txt](EXCEPTIONS.txt).
