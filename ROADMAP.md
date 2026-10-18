# Roadmap

## Next

- **Listen to the sound.** Miles comes up and streams music (docs/bringup.md
  6); nobody has heard it yet, and the samples (EOS callbacks) are untested.
- **Play in the presenter.** It shows the game; live mouse and keys, F11
  fullscreen and the window's first size (taken from the primary monitor's
  work area) are untried with this game.
- **DirectX 7 on the virtual display.** The game's default display, and the
  one with Direct3D sprite and tile caches. Needs `IDirectDraw7` patched the
  way `IDirectDraw2` is, with `DDSURFACEDESC2`.
- **A playtest suite**: the menus, character creation, the first mission, a
  fight (`tools/scripts/fight.args` and `turn_based.args` are the first two,
  checked by eye and `--damage-log` for now), a save and a load, the world
  map. Scripts run on fixed times; on a busy machine they miss clicks, so they
  should wait on the game (`--waitlog` on music, `--wait` on memory).
- **One missed conformance run.** One run in nine of the MSVC build never
  logged its primary surface; eight in a row passed after it. The harness
  now keeps `work/conformance.log`, so the next one comes with its evidence.

## Later

- High resolution and widescreen (the game has a GOG hi-res patch that
  changes six bytes; the remaster would do it in the host instead).
- Native Linux on pcrecomp's `win32hle`, as RA2 does. Needs Miles Sound System
  on win32hle (a toolkit change), and DirectPlay or a stub for multiplayer.
- Multiplayer (DirectPlay, through `CoCreateInstance`).

## Out of scope

- The editor (`FT Tools.exe`).
- `BOS_HR.exe` and other patched exes: one build, GOG's 1.27.
