# Changelog

All notable changes to this project. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and versions follow
[SemVer](https://semver.org/).

## [Unreleased]

### Added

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

The game boots, plays its movies, runs its menus and character selection, and
plays the first mission, headless.
