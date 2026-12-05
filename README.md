# Fallout Tactics — Static Recompilation

Static recompilation of **Fallout Tactics: Brotherhood of Steel** (Micro Forte /
14 Degrees East, 2001) from its shipping Win32 binary, `BOS.exe` 1.27, to
native C. The recompiled game boots, plays its movies, runs its menus and
character screens, and plays the first mission.

Built on the [pcrecomp](https://github.com/sp00nznet/pcrecomp) toolchain and
following its shared house style (layout, CLI, harness, headless mode). The
host is Red Alert 2's ([sp00nznet/redalert2-recomp](https://github.com/sp00nznet/redalert2-recomp)), the
newest pcrecomp host, with what is specific to that game taken out.

This is not a source port or a reimplementation: it runs the game's own code,
recompiled.

## Status: **v0.1.0, early.** Boots to the main menu and into the first mission, with sound, headless or in its own window, and has been played by hand into the first fight; Windows only so far.

| Stage | State |
|---|---|
| P0: pick the build | GOG's `BOS.exe` 1.27 (Patch 2), PE timestamp 2001-06-01, no DRM, not packed ([RECON.md](docs/RECON.md)) |
| RTTI class recovery | 667 classes, 973 vtables, 4,678 virtual methods |
| Function catalog (`disasm32`) | 45,162 functions, 95.1% of `.text`, about 3 minutes |
| Lift (`run_lift.py --all`) | 45,175 functions, 4.7M lines of C, **0 lift errors** |
| Host (`ft.exe`, 32-bit, pcrecomp `native32`) | the intro movies, main menu, Single Player, character selection, the Brotherhood movie, the first briefing and the first mission (Brahmin Wood) with a squad move order, headless ([bringup.md](docs/bringup.md)) |
| Display | DirectX 3 path (`-dx3`), on a virtual primary the host owns; DirectX 7 refused for now ([host.md](docs/host.md)) |
| Headless mode | `--headless --record out.mp4`: hidden window, no mode change, the primary recorded to ffmpeg |
| Sound | Miles (`mss32.dll`) runs natively: it starts, opens the device and a 3D provider, and streams the menu and mission music; not yet listened to |
| Presenter (the Direct3D 11 window) | the default display: the game in its own window, scaled, with blurred bars (from Red Alert 2); played by hand with the mouse on a 200% display into the first mission's fight (2026-10-09) |
| Debug mode | F10 menu or `--god` / `--one-hit` / `--ap` / `--ammo`: the squad takes no damage, one hit kills, the squad never runs out of action points, guns never run out of ammo; all four tried in a scripted fight in Brahmin Wood ([debug.md](docs/debug.md)) |
| Native Linux | not yet (needs Miles Sound System on win32hle) |
| Conformance harness | `tools/conformance.py`: **9/9** milestones from a fresh start to the first mission (Miles up, menu music, the mission's music), lift 0 errors, against `conformance.json`; fails on regression |

[bringup.md](docs/bringup.md) is the log of each wall and its fix.

## Screenshots

Rendered by the recompiled game and recorded headlessly (`--headless --record`),
with nothing on any screen.

| | |
|---|---|
| ![Main menu](docs/screenshots/main-menu.png) | ![Character selection](docs/screenshots/character-selection.png) |
| ![The first briefing](docs/screenshots/briefing.png) | ![Brahmin Wood](docs/screenshots/brahmin-wood.png) |

## Getting Started

You need **your own copy of Fallout Tactics**: the GOG release
(`setup_fallout_tactics_2.1.0.12.exe`, which installs `BOS.exe` 1.27). Nothing
from the game is in this repository and nothing is downloaded for you. The
lifted C is generated on your machine from your copy and is never distributed.

### Installer

1. Download `FalloutTactics-Recomp-Installer-windows-x64.exe` from the
   [latest release](https://github.com/sp00nznet/fallouttactics-recomp/releases/latest).
   It isn't signed: if Windows SmartScreen asks, click **More info**, then
   **Run anyway**.
2. Choose your GOG Fallout Tactics: the installed folder (with `BOS.exe`) or
   the folder holding `setup_fallout_tactics_*.exe`, then **Build**. It
   fetches this repository and pcrecomp as source, installs Python,
   innoextract and the Visual Studio Build Tools if they are missing (Windows
   asks for permission once) and runs `Setup.cmd`. Nothing from the game is
   downloaded.
3. Click **Play**.

### Quick start

1. Download this repository (the green **Code** button, then **Download ZIP**)
   and unzip it somewhere with 4 GB free.
2. Double-click **`Setup.cmd`**.

It checks for Python 3.10+, the `pefile` and `capstone` packages, the pcrecomp
toolkit, and Visual Studio 2022 with the C++ x86 tools (CMake and Ninja come
with it), and **asks** before installing anything (`-Yes` answers yes,
`-Game <folder or installer>` skips the question about the game). It finds your GOG install (or the GOG
installer beside this folder or in Downloads, which it unpacks with
innoextract without running it, again asking first) and puts the game in
`game\`. Then it catalogs, lifts and builds. A rerun skips finished steps. If
it stops, it says why in one sentence; the details are in `setup.log`.

It ends with `Fallout Tactics (recomp).cmd` in this folder: double-click it to
play. F10 opens the settings.

Setup.cmd runs exactly the commands in *Step by step*.

### Step by step

Prerequisites: Windows 10/11, **Python 3.10+** (`py -3 --version`), **git**,
**Visual Studio 2022** (any edition, or the Build Tools) with *Desktop
development with C++* including the x86 tools, **CMake 3.20+**, **Ninja**,
**ffmpeg** on `PATH` for `--record`, and the pcrecomp toolkit cloned **beside**
this repository as `tools`:

```
some-folder\
  tools\           <- git clone https://github.com/sp00nznet/pcrecomp tools
  fallouttactics\  <- this repository
```

1. Python packages:
   ```
   py -3 -m pip install --user pefile capstone
   ```
2. The game in `game\` (about 1.8 GB). Either copy an installed copy:
   ```
   robocopy "C:\GOG Games\Fallout Tactics" game /E
   ```
   or unpack the GOG installer without running it, with
   [innoextract](https://constexpr.org/innoextract/) (`winget install dscharrer.innoextract`):
   ```
   innoextract -e -d unpacked setup_fallout_tactics_2.1.0.12.exe
   robocopy unpacked\app game /E /MOVE
   ```
   Expected: `game\BOS.exe` and `game\core\`.
3. Headers, imports and C++ classes (seconds):
   ```
   py -3 ..\tools\tools\pe\pe_analyze.py game\BOS.exe --json work\pe_analysis.json
   py -3 ..\tools\tools\cpp\rtti.py game\BOS.exe -o work\rtti.json --seeds work\rtti_seeds.json
   ```
   Expected from `rtti.py`: `classes : 667` and `virtual methods : 4,678`.
4. The function catalog (about 3 minutes):
   ```
   py -3 ..\tools\tools\disasm\disasm32.py game\BOS.exe -o work\functions.json --seed-functions work\rtti_seeds.json
   ```
   Expected: `Functions: 45162` and `Byte coverage: ... (95.1% of code range)`.
5. Lift (about a minute):
   ```
   py -3 run_lift.py --all
   ```
   Expected: `lifted 45175   not-lifted stubs 0   errors 0`.
6. Build (from a plain terminal; `build.cmd` sets up the x86 compiler itself):
   ```
   build.cmd
   ```
7. Run, headless, to the first mission, recorded:
   ```
   build\ft.exe --headless --run --watchdog 90 --mute --record out.mp4 --args tools\scripts\to_mission.args -- -window -dx3 -nosound
   ```

The usual trip-ups: `python` opening the Microsoft Store (that is Windows'
alias; use `py -3`), and a PATH change that needs a new terminal window.

Setup.cmd was run end to end from a clean clone on 2026-12-05, the way
recomp-launcher runs it (`-Yes`, the folder holding the GOG installer): it
installed innoextract, unpacked the installer, cataloged, lifted and built in
17 minutes on an 8-core Windows VM, and conformance scored 9/9 boot milestones
on the result.

## Usage

Everything after `--` is the game's own command line (`-window`, `-dx3`,
`-dx7`, `-gdi`, `-nosound`, `-nomusic`, `-path DIR`). For now always pass
`-window -dx3`: the DirectX 7 display is refused ([host.md](docs/host.md)).

```
build\ft.exe                                     # dry run: map and bind, print the entry point
build\ft.exe --run -- -window -dx3               # play, in the presenter window (F12 scaling, F10 settings)
build\ft.exe --headless --run --watchdog 60 -- -window -dx3 -nosound
build\ft.exe --headless --run --record out.mp4 --frames 900 -- -window -dx3 -nosound
build\ft.exe --headless --run --debuglog -- -window -dx3 -nosound   # the game's own log
```

```
py -3 tools\conformance.py                       # boot to the first mission, scored against conformance.json
```

Scripted input (headless): `--move x,y@s`, `--click [c][s][a]+x,y@s`,
`--key [c][s][a]+vk@s`, `--drag x1,y1,x2,y2@s`, `--waitlog TEXT@s`; times are
seconds after the game starts. `--args FILE` reads more arguments from a file
(`tools\scripts\*.args`).

Debug mode: in the presenter's **F10** menu, *squad takes no damage*,
*one hit kills*, *squad never runs out of action points* and *guns never run
out of ammo* (or `--god`, `--one-hit`, `--ap`, `--ammo`; `--damage-log` prints
each hit and shot); [docs/debug.md](docs/debug.md).

`--original` runs the shipping machine code under the same host and input
instead of the lifted C: where the two differ, the lift is wrong.

Diagnostics: `--debuglog` (the game's compiled-out debug printf, revived),
`--native-trace` (every call into Windows), `--callbacks`, `--probe VA`, and
with a `-DFT_TRACE=ON` build `--calltrace FILE` and the other pcrecomp trace
options (`build\ft.exe --help`). The game's `OutputDebugStringA` messages are
always printed as `[ods]`.

## Building from source

Steps 5 and 6 above. `PCRECOMP` (environment, for `run_lift.py`) and
`-DPCRECOMP=` (CMake) point at a toolkit checkout other than `..\tools`; the
lifter and the runtime must come from the same tree.

## Documentation

- [docs/RECON.md](docs/RECON.md): the binary, its imports and the engine
- [docs/host.md](docs/host.md): the host, and what it changes for this game
- [docs/bringup.md](docs/bringup.md): every wall so far and its fix
- [docs/debug.md](docs/debug.md): the debug mode, the actor's known fields, and the tools that found them
- [ROADMAP.md](ROADMAP.md), [CHANGELOG.md](CHANGELOG.md)

## License

MIT for this repository's own code ([LICENSE](LICENSE)). Fallout Tactics is ©
Bethesda Softworks; none of its files, and nothing generated from them, is in
this repository.
