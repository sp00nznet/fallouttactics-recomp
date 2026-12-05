# Changelog

All notable changes to this project. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and versions follow
[SemVer](https://semver.org/).

## [Unreleased]

## [0.1.0] - 2026-12-04

### Added

- `Setup.cmd` for recomp-launcher: `-Yes` answers every install question
  (and installs git and the Visual Studio Build Tools when missing), `-Game`
  takes the folder holding the GOG installer too, and under `RECOMP_LAUNCHER`
  it never waits for Enter. The installer (`launcher/launcher.json`,
  `.github/workflows/installer.yml`) is on each release.
- Static recompilation of GOG's `BOS.exe` 1.27: catalog (45,162 functions,
  95.1% of `.text`), lift (`run_lift.py --all`, 45,175 functions, 0 errors).
- The host (`src/runtime`), from Red Alert 2's on pcrecomp `native32`:
  headless virtual display, recorder, scripted input, crash report, watchdog.
- Headless DirectDraw covers `IDirectDraw2`, which the game's DirectX 3
  display uses; `IDirectDraw4`/`7` and `DirectDrawCreateEx` are refused so the
  game cannot reach the real screen (docs/host.md).
- The game's compiled-out debug printf (`0x006BEEC0`) revived for
  `--debuglog`; its `OutputDebugStringA` messages printed as `[ods]`.
- `--` passes the rest of the command line to the game (`-window -dx3
  -nosound`).
- `tools/scripts/to_mission.args` and `move.args`: from a fresh start to the
  first mission, and a squad move order.
- A netlab recipe (`projects/fallouttactics.env` in recomp-netlab).
- Sound: Miles' setup calls logged as `[miles]` lines.
- `tools/conformance.py`: 9 boot milestones from a fresh start to the first
  mission, and lift health, against `conformance.json`; netlab runs it as QA.
- `tools/scripts/scroll.args`: the map scrolled by the arrow keys.
- `Setup.cmd`, the Quick start: finds the GOG install or unpacks the GOG
  installer (innoextract), then catalogs, lifts, builds and leaves
  `Fallout Tactics (recomp).cmd`. Tested end to end from a clean clone.
- `run_lift.py` `COLD`: ranges compiled unoptimised. The options loader
  and its 22 alias entries took MSVC 43 minutes at /O2, 2 minutes without.
- `tools/conformance.py` keeps the run's output in `work/conformance.log`.
- Debug mode: the squad takes no damage, one hit kills, from the F10 menu or
  `--god` / `--one-hit` (a patch in the lifted damage function, docs/debug.md).
- `src/runtime/debug.c`: `--find`, `--dump`, `--hw-watch`, `--actors`, for
  finding things in the running game.
- Debug mode: the squad never runs out of action points (`--ap`, patches
  after the six writes of `Actor+0x289`) and guns never run out of ammo
  (`--ammo`, the developers' own switch at `0x008BDD98`, for every gun),
  both in the F10 menu. `--damage-log` prints each hit and shot. All four
  switches tried in a scripted fight (docs/debug.md).
- `tools/scripts/fight.args` (a fight in Brahmin Wood, the squad on sentry)
  and `turn_based.args`.
- `--waitlog` also sees the music streams the host logs, so a script can wait
  for a screen's music. `--actors` shows action points.

### Fixed

- The game's window was on the real screen in every headless run: in
  `-window` mode it sets its extended style, which dropped the host's
  invisible-window bits. `SetWindowLongA` now keeps them.
- The presenter was black: the game's window clipper clipped every blit to
  the part of its (covered) window on the desktop. A clipper bound to a
  window now clips to the whole virtual screen.
- Scripted keys carry their scan code and extended bit: the game maps its
  keys by scan code, so the arrows did not scroll the map.
- The mouse in the presenter on a 200% screen: the game got half the point,
  and no click landed. It is now posted in the game window's DPI context.
- `--original` faulted in the Miles shims, which gave up a machine the
  shipping code does not have.

The game boots, plays its movies, runs its menus and character selection, and
plays the first mission, with sound, headless or in the presenter.
