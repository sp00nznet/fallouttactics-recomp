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
have; whether the shipping exe logs them too is not yet checked:

```
[ods] C:\dev\bos\game\entity\entity.cpp(1313): warning: Weapon: Unarmed: File does not exist: entities/weapons/Unarmed/Human_Punch_Basic.ent
[ods] C:\dev\bos\game\entity\entity.cpp(1313): warning: Weapon: Unarmed: File does not exist: entities/weapons/Unarmed/Human_Kick_Basic.ent
```
