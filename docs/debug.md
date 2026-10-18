# Debug mode, and how it was found

## Using it

In the presenter, **F10** opens the settings menu, which has four debug toggles:

| Toggle | Command line | What |
|---|---|---|
| **Debug: squad takes no damage** | `--god` | your squad (player 1) takes no damage from anything that goes through the game's damage function |
| **Debug: one hit kills** | `--one-hit` | any other actor that takes damage takes at least its remaining hit points |
| **Debug: squad never runs out of action points** | `--ap` | the squad's AP are filled back up after every change, so in turn-based mode they can act all turn |
| **Debug: guns never run out of ammo** | `--ammo` | a shot uses no rounds. This is **every** gun on the map, enemies' too (below) |

They start off and are not saved. `--damage-log` prints each hit (`[damage]`)
and each shot with the rounds loaded (`[ammo]`), and what the debug mode made
of it.

All four were tried in a fight in Brahmin Wood on 2026-10-18
(`tools/scripts/fight.args`, `turn_based.args`):

- no damage: two squad members hit 10 times, still at full HP (30/30, 36/36);
- one hit kills: a raider at 33 HP hit for 11 took 33 and died;
- action points: in turn-based mode, after a walk, the squad had 4.9/8,
  3.0/8 and 5.5/9 without `--ap` and 8/8, 8/8, 9/9 with it;
- ammo: one gun fired at 7, 6, 5, 4, 3 rounds loaded without `--ammo`, and
  five times at 7 with it.

Not covered yet: damage that bypasses `0x0054C910`, if there is any (poison
and radiation may; untested), and the world map.

Not done: skipping a mission. A mission ends by its own script: Brahmin
Wood's sets campaign variables (`CVAR_M01_COMPLETE`), marks the next
location visited, plays the debrief, then runs *End Mission* "World Map" once
the raider leader is dead and the squad is at the exit grid. Jumping to the
world map (`ActionEndMission`, execute `0x00680B60`) would skip all of that,
and the campaign could not go on.

## How it works

`run_lift.py` `DEBUG_PATCHES` adds a line of C after an instruction of the
lifted code; each calls into src/runtime/debug.c. The shipping code
(`--original`) is untouched.

- **Damage**: in the damage function, `0x0054C910` (`this` in `esi`), after
  it loads the actor's HP (`0x0054C95B`, `mov edx, [esi+0x281]`) and before
  it subtracts the damage (`0x0054C961`, `sub edx, ebp`), `ft_damage` changes
  the damage in `ebp`.
- **Action points** are a float at `Actor+0x289`, the most an int at
  `+0xCAE` (the HUD's `WActionPoints` gets them from Actor vtable `+0x5A0`,
  `fld [ecx+0x289]`). Six instructions write them: the refill over time
  (`0x0056F265`, vtable `+0x5F4`), the add method (vtable `+0x598`, which
  ends at `0x0056FF43`), the set method (`0x0057037D`, `0x005703AA`,
  `0x005703C3`) and the reserve spend (`0x0057060F`, `0x0057067D`). After
  each, `ft_ap` fills a squad member's back up.
- **Ammunition**: the weapon's use-ammo (Weapon vtable `+0x688`,
  `0x005DA1F0`) and has-ammo (`+0x68C`, `0x005DA320`) methods open with a test
  of the byte `0x008BDD98`, one of the developers' switches (below): when it
  is set a shot uses nothing and every gun counts as loaded. The patch
  answers `ft_inf_ammo` in its place. The weapon does not know who holds it,
  so the switch is for everyone. A shot otherwise takes the mode's rounds
  per shot from the loaded Ammo item: a handle at `Weapon+0x830`, its count
  at `Ammo+0x1AD` (Collectable vtable `+0x188`/`+0x1A4` get and set it).

## The actor, as far as it is mapped

| Field | What | Evidence |
|---|---|---|
| `+0x000` | vtable `0x0080C1D0` (`Actor`, 536 virtual methods) | RTTI |
| `+0x004` | the actor's entity index (u16); `+0x006` its serial | handles resolve through `[[0x008BC564]+0x743]` (8-byte entries, serial at +6), as `0x0054C986` does |
| `+0x163` | player index (int32): **1 is your squad**; villagers and raiders each have another | `ActionChangePlayer`'s execute (`0x00685A03`) indexes the world's players (`world+0x733`, 349-byte entries) with it; in Brahmin Wood exactly Mick, Farsight and Stitch have 1 |
| `+0x281` | current HP | written by the damage function; the HUD divides it by max HP (`fild [+0x281]`, `fidiv [+0xCA6]`) |
| `+0x289` | action points (float); the most at `+0xCAE` (int) | `WActionPoints` reads them through vtable `+0x5A0` |
| `+0x5E0` | `Stats` (vtable `0x00809434`), the SPECIAL from `+0x5E4` | `--find 8,5,7,3,5,8,4` (Mick) |
| `+0xCA6` | max HP | as above |

The object is packed (fields at odd offsets), so search byte by byte.

The exe also carries debug switches the retail build never sets: about 35
bytes from `0x008BDD79` to `0x008BDDA0` are read and never written.
`0x008BDD7C`, read right after the subtraction, gives the HP back plus one:
no damage to anyone, enemies included; it is not used here. `0x008BDD97`
skips the add-AP method for everyone, enemies included (their turns would not
end); not used. `0x008BDD98` is the infinite ammunition above.

## The tools (src/runtime/debug.c)

| Option | What |
|---|---|
| `--find 8,5,7,3,5,8,4@60` | at 60 s, every place holding those int32s in a row, with context |
| `--find w:0x051B@60` | the same for 16-bit values at any even address |
| `--dump find-0x5E4+0x1100@61` | bytes as dwords, from an address or relative to the first `--find` hit |
| `--hw-watch find-0x363@59` | a hardware write watch (debug register 0) on the game thread; each write logs the lifted function |
| `--damage-log` | each hit through the damage function and each shot, as `[damage]` and `[ammo]` lines |
| `--actors @60` | every actor: index, player, HP, max HP, AP, SPECIAL; then the HUD's squad panels and the handles they hold. `FT_ACTORS_DUMP=file` writes each actor's bytes, `FT_ACTORS_PTRS=1` lists fields pointing at objects with a vtable |

pcrecomp's trace options take `--watch` first, hence `--hw-watch`. Every read
of a pointer is checked against its region first: the host's vectored crash
handler sees a fault before any `__try` would, and ends the run.

How the damage function was found: `--find` located Mick's stats, `--dump`
around them showed the `Actor` vtable and 37 (his HP) at `+0x281` and
`+0xCA6`; nineteen instructions write `+0x281`, and the one that subtracts a
value and then tests a flag is the damage. The player index came from the
code that changes it (`ActionChangePlayer`), after field-by-field comparison
of 71 actors found nothing.
