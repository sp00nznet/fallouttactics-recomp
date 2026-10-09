# Roadmap

## Next

- **Sound.** Every run so far is `-nosound`. Miles (`mss32.dll`, 60 imports,
  EOS and stream callbacks into the game) through native32 on Windows.
- **The presenter.** It is built in (from Red Alert 2), but has not been run
  with this game: the game in its own Direct3D 11 window, scaling, fullscreen.
- **DirectX 7 on the virtual display.** The game's default display, and the
  one with Direct3D sprite and tile caches. Needs `IDirectDraw7` patched the
  way `IDirectDraw2` is, with `DDSURFACEDESC2`.
- **A conformance harness** (`tools/conformance.py`), as RA2's: boot milestones
  from the debug log and `[ods]` lines, the frame checksums moving, lift health
  against a baseline. Fails on regression.
- **A playtest suite**: the menus, character creation, the first mission, a
  fight, a save and a load, the world map.
- **`--original`**: run the shipping machine code under the same host, to tell
  lift bugs from host bugs (oracle.c is in, untried here).
- **Setup.cmd**, the Quick start: find the GOG install or unpack the
  installer, catalog, lift, build, and leave a launcher.

## Later

- High resolution and widescreen (the game has a GOG hi-res patch that
  changes six bytes; the remaster would do it in the host instead).
- Native Linux on pcrecomp's `win32hle`, as RA2 does. Needs Miles Sound System
  on win32hle (a toolkit change), and DirectPlay or a stub for multiplayer.
- Multiplayer (DirectPlay, through `CoCreateInstance`).

## Out of scope

- The editor (`FT Tools.exe`).
- `BOS_HR.exe` and other patched exes: one build, GOG's 1.27.
