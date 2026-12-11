# Findings log

Measured facts and things tried, so nobody has to rediscover them. Newest first.
Each entry: what was tried or observed, what happened, and what we decided.
Mark anything not yet confirmed in-game as **unverified**.

---

## 2026-12-11: Research before iteration 1 (unverified in-game)

**Show Player In Inventory's camera** (source, v3.0.10)
- Runs a FLICK camera session with `kResumable`, base `kThirdPerson` (or `kOffset` when
  the player is seated). A newer session pauses it instead of ending it, and it resumes when
  that one ends. This is how we take the camera without touching its code.
- It frames the body beside the item list: the framing rect's X comes from the list's right
  edge (`itemList->root` bounds) plus `fFrameShift`. With the list hidden it still frames
  beside where the list was, which is why we take the camera rather than adjust its settings.
- It drives the camera from the menu's `AdvanceMovie` (vfunc 0x5): `FUCK::UpdateCamera` after
  the original call, every frame, paused or not.
- It only frames the player in vanilla menus (inventory, magic, barter, container, gift,
  crafting, book). A brand-new menu would have no character in it.
- It stores its settings in FLICK's per-plugin store; other plugins (Menu Studio) can write
  them, and it reloads on FLICK's settings-saved event.

**FLICK camera API (v10)**
- `kContinueView`: a session over a resumable one with the same subject and base carries on
  its camera exactly (framing, FOV, flags), so the handover can't be seen. On end, the paused
  session eases back to its own framing.
- `SetCameraBodyFraming(client, true, rect, margin)`: rect is -1..1 on both axes, X right,
  Y up; `halfHeight` is half the share of screen height the body fills.
- `SetCameraUpperBody(client, false)` forces head-to-toe framing.

**Menu Studio**
- Its action strip is a FLICK `IWindow` with `kPassInputToGame` set whenever the cursor isn't
  over it, so the game keeps the mouse elsewhere. Our boxes use the same pattern.
- Note from its source: holding input in a FLICK window pauses the Scaleform movie.

- Consequence for us (unverified): while the cursor is over a box, the inventory's
  `AdvanceMovie` may stop, and our camera tick and equipment refresh run from there.
  Harmless while the game is paused; watch for a camera stall in testing.

**Grid Inventory**
- Community Shaders' Frame Generation puts a D3D11-to-D3D12 proxy in place; the backbuffer
  then reads as R10G10B10A2 and is not the presented surface. Matters for iteration 2's
  item images if they read the backbuffer.
- Chroma keying item renders failed on alpha-blended items (veils came out as solid sheets);
  reading the engine's real alpha worked. FLICK's model renderer has a `transparent` option.

**Inventory list paths**
- SkyUI: `_root.Menu_mc.inventoryLists`. Vanilla: `_root.Menu_mc.InventoryLists_mc`.
  Fallback: the engine's `itemList->root`.
