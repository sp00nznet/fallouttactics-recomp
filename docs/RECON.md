# Recon: the binary

## The build

GOG's Fallout Tactics (`setup_fallout_tactics_2.1.0.12.exe`, GOG game ID 3)
installs two game executables:

| File | What it is |
|---|---|
| `BOS.exe` | version 1.27 (Patch 2), PE timestamp 0x3B16DC4D (2001-06-01). **The one lifted.** |
| `BOS_HR.exe` | the same exe with GOG's hi-res patch applied: 6 bytes differ (resolution constants) |
| `FT Tools.exe` | the mission editor |
| `TacticsLauncher.exe` | GOG's launcher, which picks one of the above |

`BOS.exe` is MSVC 6 (linker 6.00), not packed, and has no DRM: the GOG build
needs no unwrapping step. `run_lift.py` and the host check the PE timestamp,
because hooks and seeds are at this build's addresses.

```
Image Base:    0x00400000
Entry Point:   0x007A441C
.text     VA 0x00001000  VSize 0x003FB000
.rdata    VA 0x003FC000  VSize 0x00098000
.data     VA 0x00494000  VSize 0x0002CEF8
.rsrc     VA 0x004C1000  VSize 0x00006000
.reloc    VA 0x004C7000  VSize 0x00057000
```

## Imports

214 functions from 8 DLLs: `DDRAW` (DirectDrawCreate, DirectDrawEnumerateA),
`DSOUND` (by ordinal), `GDI32`, `KERNEL32`, `USER32`, `ole32`
(CoCreateInstance: DirectPlay for multiplayer), `binkw32` (11 Bink calls, for
the movies) and `mss32` (60 Miles Sound System calls, 2D and 3D samples and
streams). `binkw32.dll` and `mss32.dll` ship in the game folder; Miles loads
its providers from `miles\`.

Not imported but loaded at run time: `DDRAW.DLL` again, by `LoadLibraryA`,
for `DirectDrawCreateEx` and `DirectDrawEnumerateExA` (the DirectX 7 display).

## The engine

The source paths left in the exe (`C:\dev\phoenix\...`, `C:\dev\bos\...`) show
two layers: **Phoenix**, Micro Forte's engine (display, render, file system,
GUI), and **BOS**, the game.

Phoenix has three displays, picked on the command line:

| Switch | Display |
|---|---|
| `-dx7`, `-7` | DirectX 7 (`dd7_*.cpp`, `DirectX7Render`), the default: IDirectDraw7 and, for D3D capable cards, Direct3D 7 |
| `-dx3`, `-3` | DirectX 3 (`dd3_*.cpp`, `DD3Display`): DirectDrawCreate, then IDirectDraw2 |
| `-gdi`, `-g` | Windows GDI (CreateDIBSection, BitBlt) |

When DirectX 7 cannot be set up it says `Failed to init DirectX7, trying
version 3` and falls back by itself. The other switches: `-window`/`-w`,
`-fullscreen`/`-f`, `-nosound`/`-s`, `-nomusic`/`-m`, `-path DIR`.

The game reads `core\bos.cfg` (display size and depth, sound provider) and
`core\*.bos` (its data archives). It writes errors through
`OutputDebugStringA` (`C:\dev\bos\main.cpp(338): **fatal error**`) and has a
debug printf compiled out to a bare `ret` at **0x006BEEC0**, with 112 callers
(`Start D3D device enumeration`, `GameApplication::init()`...).

## Class map

`rtti.py`: 674 type descriptors, 973 complete object locators and vtables,
667 classes, 4,678 virtual methods (4,674 attributable to one class).
