# Debug mode, and how it was found

## Using it

In the presenter, **F10** opens the settings menu, which has two debug toggles:

- **Debug: squad takes no damage**: your squad (player 1) takes no damage
  from anything that goes through the game's damage function.
- **Debug: one hit kills**: any other actor that takes damage takes at least
  its remaining hit points.

They start off and are not saved. On the command line: `--god` and `--one-hit`.

Not covered yet: damage that bypasses `0x0054C910`, if there is any (poison
and radiation may; untested), and anything that is not hit points (AP,
ammunition, the world map).

## How it works

`run_lift.py` `DEBUG_PATCHES` adds one line of C to the lifted damage
function, `0x0054C910` (`this` in `esi`): after it loads the actor's HP
(`0x0054C95B`, `mov edx, [esi+0x281]`) and before it subtracts the damage
(`0x0054C961`, `sub edx, ebp`), the damage in `ebp` is changed by `ft_god`
and `ft_one_hit` (src/runtime/debug.c). The shipping code (`--original`) is
untouched.

## The actor, as far as it is mapped

| Field | What | Evidence |
|---|---|---|
| `+0x000` | vtable `0x0080C1D0` (`Actor`, 536 virtual methods) | RTTI |
| `+0x004` | the actor's entity index (u16); `+0x006` its serial | handles resolve through `[[0x008BC564]+0x743]` (8-byte entries, serial at +6), as `0x0054C986` does |
| `+0x163` | player index (int32): **1 is your squad**; villagers and raiders each have another | `ActionChangePlayer`'s execute (`0x00685A03`) indexes the world's players (`world+0x733`, 349-byte entries) with it; in Brahmin Wood exactly Mick, Farsight and Stitch have 1 |
| `+0x281` | current HP | written by the damage function; the HUD divides it by max HP (`fild [+0x281]`, `fidiv [+0xCA6]`) |
| `+0x5E0` | `Stats` (vtable `0x00809434`), the SPECIAL from `+0x5E4` | `--find 8,5,7,3,5,8,4` (Mick) |
| `+0xCA6` | max HP | as above |

The object is packed (fields at odd offsets), so search byte by byte.

The exe also carries debug switches the retail build never sets: bytes
`0x008BDD7B` to `0x008BDD7E` are read and never written. `0x008BDD7C`, read
right after the subtraction, gives the HP back plus one: no damage to anyone,
enemies included. It is not used here.

## The tools (src/runtime/debug.c)

| Option | What |
|---|---|
| `--find 8,5,7,3,5,8,4@60` | at 60 s, every place holding those int32s in a row, with context |
| `--find w:0x051B@60` | the same for 16-bit values at any even address |
| `--dump find-0x5E4+0x1100@61` | bytes as dwords, from an address or relative to the first `--find` hit |
| `--hw-watch find-0x363@59` | a hardware write watch (debug register 0) on the game thread; each write logs the lifted function |
| `--actors @60` | every actor: index, player, HP, max HP, SPECIAL; then the HUD's squad panels and the handles they hold. `FT_ACTORS_DUMP=file` writes each actor's bytes, `FT_ACTORS_PTRS=1` lists fields pointing at objects with a vtable |

pcrecomp's trace options take `--watch` first, hence `--hw-watch`. Every read
of a pointer is checked against its region first: the host's vectored crash
handler sees a fault before any `__try` would, and ends the run.

How the damage function was found: `--find` located Mick's stats, `--dump`
around them showed the `Actor` vtable and 37 (his HP) at `+0x281` and
`+0xCA6`; nineteen instructions write `+0x281`, and the one that subtracts a
value and then tests a flag is the damage. The player index came from the
code that changes it (`ActionChangePlayer`), after field-by-field comparison
of 71 actors found nothing.
