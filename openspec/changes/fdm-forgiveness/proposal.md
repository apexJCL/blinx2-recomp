## Why

An outside player reported (Discord, relayed 2026-12-23) that BLiNX 2's Full Diagonal Movement mod feels less forgiving than BLiNX 1's diagonal run. The spike found that the mod's speed curve matches BLiNX 1's near the diagonal. It found two causes elsewhere:

1. **What ships.** BLiNX 1 ships `input.pad_square_left` on. BLiNX 2 ships it off and `input.stick_ramp_ms = 60`. Without Square left stick, a round pad's diagonal reads about the unit circle, so the mod gives 1.00 to 1.08, and only sometimes. The ramped keyboard's corners stay round (1.00).
2. **The pad read.** BLiNX 2's `pad_poll` (`sub_0021C290`) zeroes an axis under 0.4 (`0x3DED60`). BLiNX 1's read (`sub_00076E20`) zeroes it under 0.25. So BLiNX 2 gives no gain within 21.8° of a straight line, where BLiNX 1 gives 1.06 to 1.11 from 14°, and partial pushes off the diagonal lose their small axis.

The user's decisions (2026-12-23):

- the mod squares the stick itself when Square left stick is off;
- BLiNX 1's 0.25 read is not a setting: it applies whenever the mod is on, and stock keeps 0.4;
- the 0.25 read is limited to the left stick if possible.

## What changes

- `src/fdm_mod.c`: the existing pow pre hook (return `0x17C8FC`), for a live pad in the walk's normal mode, does the following:
  - reads the walk's pad's raw left stick;
  - squares it with the toolkit's `xbox_InputSquareStick` unless Square left stick is on;
  - writes BLiNX 1's read of it (0.25 per axis) into the walk's x and y.

  The factor `g` is computed from those values, as before.
- `src/fdm_logic.h`: `fdm_axis` and `fdm_walk_stick`, pure and tested.
- Texts:
  - the help and the About drop "needs Square left stick";
  - the Square left stick row's help says the mod does not need it;
  - the Status row drops its "Turn on Square left stick" hint.
- `docs/env.md` rows; `scripts/test_fdm.py`.

No new hook slot, no gen change, no toolkit change.

## Impact

- **Off (the default, every golden):** nothing changes. The hooks do not run and no guest memory is written.
- **On:** only the walk's x and y change, which covers its speed, its heading, its walk or run state and player `+0xAC`. The pad record, the camera stick, the menus, `sub_0021C760` and every other reader of the left stick keep the game's 0.4 read.
