## Context

The tracker item desk model and Mac sweeps (`runs/ITEM/`): with the same stick reaching the walk, BLiNX 2 + FDM gives BLiNX 1's speed within 0.02. Both games use the same (L - 0.4) / 0.6 curve and the same 0.125 ease, and a jump keeps the boosted speed. The differences are the shipped Square left stick setting and the per-axis read deadzone.

## D1. The left stick only, in the walk

The read deadzone is the double `0x3DED60`. It is read at eight sites, all compared against the one constant:

- four in `pad_poll` `sub_0021C290`, one per axis (LX, LY, RX, RY), writing the pad floats at +0x14, +0x18, +0x1C and +0x20;
- four in `sub_0021C760`, an "any stick past the deadzone" test over all four axes.

A poke cannot tell the left stick from the right one, so it would move the camera stick and every menu as well. The raw sThumbs stay in the pad record (+0x0A to +0x10, copied from XInputGetState by `pad_poll`). So the mod re-derives the left stick from them, only for the walk. At the pow call (return `0x17C8FC`, already hooked), the walk's x `[esp+0x18]`, y `[esp+0x38]`, deadzone `[esp+0x28]` and pad `[esp+0x20]` are final, and the walk reads x and y again right after the call (L at `0x17C91F`, heading atan2 at `0x17C979`). Writing them there changes the walk alone.

Guards:

- **Normal mode only:** the deadzone must be 0.4. The `+0x38` mode (deadzone 0.6, y forced to 0) stays stock.
- **Only while the walk reads the stick:** `[esp+0x44]` and `[esp+0x188]` must both be 0 (`0x17C87D`).
- **A live pad:** `fdm_live_pad`, as before.
- **Consistency:** the walk's x and y must equal the pad record's own floats at +0x14 and +0x18, within 1e-6. The walk copies them, so they match exactly, and a value a hundredth off is another value. If they differ (another writer, a stale pointer), the walk's own values stand. The mod writes the log line "the walk's stick ... is not its pad's read" once, behind the normal mod log, and the Status row shows "stock stick" while the last walk fell back.

The pad record's floats are the game's 0.4 read cut to hundredths, toward zero. A Mac probe (`runs/ITEM/b2-probe`) found 0.70 at pad +0x14 and +0x18 for a raw 23170 (0.7071). The code that cuts is not located, so the guard compares against the floats themselves rather than a copy of the cut. The first mod-on build compared against the uncut read, failed on every walk and left the stick stock (`runs/ITEM/b2-on-round`).

The cut stays in `fdm_axis` only for the 0.25 output, so the walk sees BLiNX 1's read in the game's own steps. It runs at single precision, as the game runs the x87, so a full 32767 reads 1.00.

Inside the game's 0.4 band, both floats are 0 and the guard holds trivially, so stillness rests on the other three guards. A Mac run held the stick at (0.3, 0.3) through a text box, the pause menu and a cutscene (`runs/ITEM/b2-creep`); see tasks.md for the result.

## D2. Squaring

When `xbox_InputPadSetup().square_left` is 0, the raw stick goes through the toolkit's own `xbox_InputSquareStick` (rim only, angle kept) before the 0.25 read. This is the order BLiNX 1 sees with its shipped Square left stick: the toolkit squares, then the game reads. When Square left stick is on, a host pad is already squared, so it is not stretched twice.

The keyboard under a ramp gives (23170, 23170) on a two-key diagonal with Square left stick off. That is squared to the corner, as BLiNX 1's keyboard (no ramp) reads it.

The cost: a square-gate pad (none on PC) pushed part way would read a little long.

## D3. What sees it

The walk's x and y feed four things: its speed (L, then `g`), its heading, its walk or run state, and player `+0xAC`. With BLiNX 1's read all four follow the stick as BLiNX 1's do, and the animation state stays consistent with the speed. The speed table scaling (`g`) and its restores are unchanged. Nothing global is written, so there is nothing to restore when the mod turns off or the game exits: the frame values live for one call.

## D4. Texts

The help, the About and the Status row no longer ask for Square left stick. The link row stays, with help "Not needed here: the mod squares the stick for running itself."

## Risks

- **Heading near a straight line:** the walk's cardinal snap narrows from ±21.8° to ±14° with the mod on, as in BLiNX 1.
- **Shake test:** the pad record is unchanged, so any test on it is the game's.
- **Online co-op (known constraint):** the walk's stick now depends on two host-local values: `mods."fdm.enable"` and Square left stick, and with them the toolkit's double-precision squaring runs inside the simulation. A lockstep session must agree on both settings on every peer, or carry the walk's post-mod x and y, before FDM can be on in a session. The follow-up is filed; this change does not address it.
