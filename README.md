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

## Item pictures

The boxes and grid show pictures from the **icon pack** that comes with this mod
(`Data/SKSE/Plugins/EnhancedCharacterMenu/IconPack/`): base game, DLC and Creation Club weapons,
armour, torches and spells. Nothing to set up.

Pictures for modded items (optional): run [Grid Inventory](https://www.nexusmods.com/skyrimspecialedition/mods/188733)
once to photograph your own load order. While Grid Inventory is on, turn this mod off (both change the
inventory screen). In Grid Inventory's settings (F5), go to Icons and press **Precache All**, then quit
without saving and turn Grid Inventory off again. Its `GridInventory_icons.pak` stays in MO2's Overwrite,
and this mod reads it first.

Items with no picture show their name, or can be photographed by this mod instead
(*Render what has no picture*, in the settings).

### Making the icon pack (mod author)

1. Run Grid Inventory's **Precache All** as above, on a profile without armour or weapon retextures
   (their pictures would ship in the pack).
2. Turn this mod back on, open the inventory, and in its settings, under Diagnostics, press **Make icon pack**.
3. The PNGs are written to `Data/SKSE/Plugins/EnhancedCharacterMenu/IconPack/` (MO2: Overwrite).
   Put that folder in the release archive next to the DLL.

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
