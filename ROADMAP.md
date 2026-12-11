# Roadmap

Built in iterations. Each one has to work in-game before the next starts.

## Iteration 1: the screen and the camera (in progress)

- [ ] When the inventory opens, the character is framed **dead centre** with the **whole body** in view
- [ ] **Zoom**: mouse wheel and a settings slider change how much of the screen the character fills
- [ ] Ten boxes: power, right hand, left hand, ring 1, ring 2 on the left; head, body, hands, feet, neck on the right
- [ ] Each box shows the name of what's equipped in that slot (placeholder until item images arrive)
- [ ] The item list is hidden while the character screen shows; a hotkey (G) switches back and forth
- [ ] Settings panel in FLICK: box size, spacing, column positions, opacity, camera zoom and offsets
- [ ] Layout edit mode: drag each box where you want it
- [ ] Closing the inventory puts everything back as it was

**Done when** all of the above works in-game with Show Player In Inventory, and the log
explains anything that goes wrong.

## Iteration 2: item images

- [ ] Photograph each equipped item's 3D model with FLICK's model renderer and show it in its box
- [ ] Cache the images on disk so each item is only rendered once
- [ ] Icons for things with no model: spells, powers, shouts

## Iteration 3: hover grids and equipping

- [ ] Hovering a box opens a grid of every matching item in the inventory
- [ ] Click to equip, right-click to unequip, through the game's own equip system
- [ ] Gamepad navigation

## Later

- Ring 2: support multi-ring mods when one is installed (greyed out otherwise, as vanilla allows one ring)
- Stats panel (armour rating, damage), Destiny's "power" equivalent
- Menu Studio integration: a button on its action strip, and hiding the item preview through its API
- Other menus Show Player In Inventory supports (barter, containers)
- Transparent PNG export of the character

## Decisions so far

- **Background**: Menu Studio, not our own. It already does a studio void and lighting.
- **UI**: FLICK (ImGui), the same framework Show Player In Inventory and Menu Studio use, not an HTML framework.
- **Where it lives**: inside the inventory menu, as Show Player In Inventory only frames the
  character in vanilla menus. The item list is hidden while our screen shows.
- **Camera**: Show Player In Inventory's FLICK camera session is resumable, so ours pauses it
  while the character screen shows and hands it back on close.
- **Ring 2**: greyed out in vanilla, as the game allows one ring.
- **Grid Inventory**: not supported, as it replaces the inventory menu.
- **Runtimes**: SE 1.5.97 and AE 1.6.x in one DLL. AE 1.7 once tested. No VR.
