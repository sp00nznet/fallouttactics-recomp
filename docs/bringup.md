# Bring-up log

Each wall, in the order it was hit, and what fixed it. Runs are headless
(`--headless --run --record`), with the game told `-window -dx3 -nosound`.

## 1. Catalog and lift (2026-10-08)

`disasm32` with the RTTI seeds: 45,162 functions, 95.1% of `.text`, in 3
minutes. The data scan found 22,699 functions reachable only through data
pointers (vtables, callbacks, the CRT's tables), about half the total.
`run_lift.py --all`: 45,175 functions (two branch targets outside the catalog
added), 4.7M lines of C, 0 errors, 319 bodies with no terminator. No toolkit
change was needed for either.

## 2. The debug printf

Like Red Alert 2's, the game's debug printf is a bare `ret` in the retail
build: `0x006BEEC0`, found by following the string `Start D3D device
enumeration` to its one call. A `run_lift.py` hook gives it a body, and
`--debuglog` prints the game's log from the first line:

```
[game]     GameApplication::init()
[game]     StandardApplication::init()
```

## 3. No display: DirectX 7 refused, enumeration refused with it

The first run refused both `DirectDrawCreateEx` and `DirectDrawEnumerateExA`.
Init went through, the main loop ran, and nothing was ever drawn:
`Select and create Render Object` was followed at once by
`WWindowManager::closeDisplay()`. The game's `OutputDebugStringA` output,
now printed, said what was happening:

```
[ods] C:\dev\phoenix\display\display_manager.cpp(49): warning: Failed to init DirectX7, trying version 3
```

Enumeration changes nothing on screen, so `DirectDrawEnumerateExA` is now the
real one; only `DirectDrawCreateEx` is refused.

## 4. The DirectX 3 display works through IDirectDraw2

Display set up, still no `CreateSurface` through the patched vtable, yet the
game blitted every frame (`call [ecx+0x14]`, `IDirectDrawSurface::Blt`, from
`0x00786F30`). It had asked the DirectDraw object for `IDirectDraw2`, whose
vtable was not patched, so its primary was the real screen's. Fixed in the
host (host.md): `QueryInterface` patched, `IDirectDraw2` given the same
patches, `IDirectDraw4` and `7` refused. After that:

```
[headless] SetCooperativeLevel(0x8) -> NORMAL|MULTITHREADED: 0x00000000
[headless] CreateSurface(flags 0x1 caps 0x4200 800x600) primary -> 0x00000000 016D1558
[headless] CreateSurface(flags 0x7 caps 0x4000 800x600) -> 0x00000000 016D1238
```

and the recording showed the opening titles ("Brian Fargo presents"), then
the intro movie, decoded by Bink into the virtual primary.

## 5. Through the menus into the first mission

With scripted input (`tools/scripts/to_mission.args`): two Escapes skip the
logos and the intro to the main menu (a third exits the game cleanly, as
Escape on the main menu does), Single Player, New, Take (Mick), the
Brotherhood movie and the first briefing. The first mission, Brahmin Wood,
loads and runs: the map, the squad, the HUD and minimap, the action-point
bar refilling. `tools/scripts/move.args` selects Mick and clicks across the
fence, and he walks there.

The game logs two warnings on the way in, about files its data does not
have. The shipping code logs them too (`--original`, section 10), so they
are the game's own:

```
[ods] C:\dev\bos\game\entity\entity.cpp(1313): warning: Weapon: Unarmed: File does not exist: entities/weapons/Unarmed/Human_Punch_Basic.ent
[ods] C:\dev\bos\game\entity\entity.cpp(1313): warning: Weapon: Unarmed: File does not exist: entities/weapons/Unarmed/Human_Kick_Basic.ent
```

## 6. Sound

Run without `-nosound` (and with `--mute`, so the session is silent), Miles
comes up natively through native32 and the game plays on into the mission.
The host logs Miles' setup calls (host.md):

```
[miles] AIL_startup -> 1
[miles] AIL_waveOutOpen -> 0, driver 13D32308 (ok)
[miles] AIL_open_3D_provider -> 4 (The A3D library could not be loaded)
[miles] AIL_open_3D_provider -> 8 (Unable to initialize DirectSound 3D 7+ support)
[miles] AIL_open_3D_provider -> 0 (ok)
[miles] AIL_open_stream(G:/recomp/pc/fallouttactics/game/core/music/gui/MX_ENV_MENU_MAIN2.mp3) -> 13D78090
[miles] AIL_open_stream(G:/recomp/pc/fallouttactics/game/core/music/mission/MX_ENV_DES2.mp3) -> 13D78090
```

The game probes each 3D provider in `miles\`; A3D and the hardware ones fail
as on any current PC, the software ones open. Nobody has listened to it yet.

## 7. The game's window was on the screen

In `-window` mode the game sets its window's extended style outright
(`0x0078489C`: `SetWindowLongA(hwnd, GWL_EXSTYLE, ...)`, then `ShowWindow`),
which took off the layered, alpha-0, click-through bits the host had put on.
Every headless run until then had a blank white 800x600 window on the real
screen. Now a top-level window keeps those bits whatever the game sets.

## 8. The presenter was black: the window clipper

In the presenter the window opened and drew at 21 pictures a second, all
black, and the host's own recording of the primary was black too
(`checksum 00000000`). In `-window` mode the game attaches a clipper bound to
its window to the primary, and DirectDraw clips each blit to the part of that
window visible on the desktop. The presenter covered it, so everything was
clipped away. Headless had the same bug waiting for any window over that
spot. A clipper given a window now gets the whole virtual screen as its clip
list instead (host.md), and the presenter shows the game.

## 9. Keys by scan code

Escape worked, but the arrow keys did not scroll the map. The scripted
input posted `WM_KEYDOWN` with `lParam = 1`, no scan code and no extended bit,
and the game maps its keys (`core\keys.cfg`: `right = {scrollRight}`) by scan
code. `input.c` now builds the lParam the keyboard would, and
`tools/scripts/scroll.args` scrolls to the village.

## 10. `--original`

`--original` runs the shipping machine code under the same host, shims and
scripted input: the reference a lifted run is compared against. Its first
run faulted inside the host, a write to `0x000000B0`: the Miles shims give up
the machine around their native call, as the bridge does, and in `--original`
there is no machine. They skip that there. The shipping code then reaches the
first mission with `to_mission.args` exactly as the lifted code does, the same
`[ods]` warnings included.

## 11. A 43-minute chunk

Setup.cmd's first run from a clean clone built with MSVC (the farm uses
clang-cl), and one chunk, `recomp_0027.c`, took 43 minutes of the build's
45. It holds `sub_00650640`, the options loader (every `bos.cfg` key), and 22
alias entries inside it: catch continuations, which have to be dispatchable,
so each is lifted as its own function from there to the end of the body.
That is 23 overlapping copies of up to 18,000 lines. Size alone is not the
problem: `recomp_0005.c` has a 21,000-line body and compiles in normal time.
With `#pragma optimize("", off)` around that family the chunk compiles in
2 minutes, and the loader runs once, at start. `run_lift.py` `COLD` names the
range.

The first conformance run of that build missed three milestones (no primary
surface logged, no picture, no mission); eight runs after it passed 9/9, and
the harness now keeps its log.

## 12. The mouse at 200% display scaling

The first live play in the presenter: the game's cursor matched the player's
at the picture's corner and fell behind it in proportion (half way on a 4K
screen at 200%), and nothing could be clicked. The presenter mapped the
point correctly; Windows then rescaled the posted message between the
presenter's thread (per-monitor DPI aware) and the game's window (unaware),
halving it. A test script showed the same rescaling of a posted point, 469 in,
235 out. The presenter now posts from the game windows' unaware context, as
its hit test already did. The virtual monitor (100%) cannot show the bug;
the fix was confirmed by a player on the 200% screen, through a fight in
Brahmin Wood. `FT_MOUSE_LOG=1` prints both ends of the path.
