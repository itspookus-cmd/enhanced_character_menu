# Enhanced Character Menu: project rules

SKSE plugin (C++23, CommonLibSSE-NG) that turns Skyrim's inventory into a Destiny-style
character screen: character dead centre, five equipment boxes per side. Built on top of
Show Player In Inventory (camera) and FLICK (UI, camera API). Menu Studio provides the
background. See README.md and ROADMAP.md.

## How we work

- Iterations: each one must work in-game before the next starts. ROADMAP.md holds the list.
- Nobody on the coding side can run Skyrim. Every build is tested by the project owner.
  So: log generously (what was found, which path was taken, why something was skipped),
  and expose debug state in the FLICK settings panel's Diagnostics section.
- Record measured results in docs/FINDINGS.md: tried X, saw Y, decided Z. Mark anything not
  confirmed in-game as unverified. Don't delete old entries; correct them with a new one.
- The DLL is built by GitHub Actions on Windows (`.github/workflows/build.yml`). A change
  isn't done until that build passes.
- CI keeps the build folder between runs, keyed on the CommonLib commit, and stamps CommonLib's
  sources with a fixed old time so Ninja keeps its cached objects. A build that only changes
  our sources should take a few minutes; the Build step's log line says how many objects were
  compiled. The first build after changing CommonLib, vcpkg or the CMake files is a full one.
  Caches made on `main` are shared with every branch; a branch's own caches are not.
- Docs-only changes (`*.md`, `docs/`) don't trigger a build.

## Code rules

- Engine state (`RE::` singletons, camera, Scaleform) only on the main thread: menu events,
  the InventoryMenu `AdvanceMovie` hook, `OnAsyncInput`, or `SKSE::GetTaskInterface()->AddUITask`.
- FLICK `Draw()` runs on the render thread. Draw from snapshots; request changes through
  flags that the main thread applies.
- Never queue an SKSE task from inside a task to get "the next frame": SKSE runs the queue until
  it's empty, so that loops forever in one frame and freezes the game. Per-frame main-thread work
  goes through `CharacterScreen::RequestFrameTick()` / `FrameTick()`.
- Never leave the game changed after the menu closes: restore anything hidden or moved.
- Pinned dependencies: CommonLib (`extern/CommonLibSSE`) and the FLICK API (`src/API`) are
  the same commits Show Player In Inventory builds against. Bump them deliberately.
- FLICK API is v10. Connect fails if the installed FLICK is older than the header.

## Layout

- `src/main.cpp`: plugin entry
- `src/API/`: FLICK API headers (submodule, do not edit)
- `extern/CommonLibSSE/`: CommonLib (submodule, do not edit)
- `docs/FINDINGS.md`: findings log
