# The host

`ft.exe` is a 32-bit Windows program on pcrecomp's `runtime/native32`.
`src/runtime/host.c` is everything specific to this game; the rest is the
toolkit's. It started as a copy of Red Alert 2's host (sp00nznet/redalert2-recomp), the
newest pcrecomp host, and that repo's `docs/host.md` explains the shared parts
(the native bridge, headless windows, the recorder, the presenter). This file
covers what is different here.

## Taken out of RA2's host

HD voxels, the sidebar fix, the Blowfish COM server and the game-resolution
menu were RA2's own, and are gone. RA2's `--press`/`--select` (its menus are
Win32 dialogs) are still in `input.c` but mean nothing here: Fallout Tactics
draws its own GUI, so scripts use `--move`, `--click` and `--key`. Script times
count from the start of the game, not from RA2's main-menu dialog.

## Added for this game

| Import | Mode | Why |
|---|---|---|
| `RegisterClassExA` | virtual display | the game registers its window class with the Ex call; RA2 used `RegisterClassA`. Same wrap: activation messages always say "active" |
| `OutputDebugStringA` | always | the game reports errors this way (a missing file, a fatal error with its usage text): printed as `[ods]` |
| `GetProcAddress` | virtual display | `DirectDrawCreateEx` is refused (below) |

Everything after `--` on the host's command line becomes the game's command
line (`GetCommandLineA`), so `-window -dx3 -nosound` reach it. `--args FILE`
splices the file's arguments in where `--args` was, ahead of any `--`.

`run_lift.py` `HOOKS` gives the compiled-out debug printf at `0x006BEEC0` a
body; `--debuglog` prints it.

## The virtual display: DirectX 3 only, for now

The game has three displays (RECON.md). The default, DirectX 7, loads
`DDRAW.DLL` itself and asks `GetProcAddress` for `DirectDrawCreateEx`. That
would hand the game a real, unpatched `IDirectDraw7`: an exclusive mode change
on the real screen. So, until the virtual display covers `IDirectDraw7`, the
host refuses it. The game then says `Failed to init DirectX7, trying version
3` and uses its DirectX 3 display, and runs are started with `-dx3` anyway.

The DirectX 3 display calls `DirectDrawCreate` (patched, as in RA2) and then
`QueryInterface`s the object for **IDirectDraw2**, whose vtable is a separate
one. With only RA2's patches the game's surfaces were made through the
unpatched `IDirectDraw2::CreateSurface`, so its primary was the real one. Now
`QueryInterface` is patched too: an `IDirectDraw2` gets the same five patches
(`Release`, `CreateSurface`, `GetDisplayMode`, `SetCooperativeLevel`,
`SetDisplayMode`, whose v2 form also takes a refresh rate and flags), and
`IDirectDraw4` and `IDirectDraw7` are answered `E_NOINTERFACE`, so no interface
that could reach the real screen is ever handed out.

The mode is 800x600x32 (`core\bos.cfg`); with `-window` the game never calls
`SetDisplayMode`, so the host's default mode is that size.

The frame counter (`host_frame_count`) still counts blits through
`IDirectDrawSurface`'s vtable only, and reads 0 here: the game blits through
a later surface interface. The recorder does not need it (it reads the primary
at 30 fps); the presenter falls back to copying every 33 ms.
