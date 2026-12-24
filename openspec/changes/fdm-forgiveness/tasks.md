## 1. Implementation
- [x] 1.1 `fdm_axis`, `fdm_walk_stick` in `src/fdm_logic.h`
- [x] 1.2 `blinx1_read` in the pow pre hook (`src/fdm_mod.c`)
- [x] 1.3 Texts: help, About, Status, Square left stick row
- [x] 1.4 `docs/env.md` rows, `scripts/test_fdm.py`

## 2. Gates
- [x] 2.1 Mac build; `uv run pytest scripts`, ruff
- [x] 2.2 Stock goldens (mod off): Metal, and D3D11 native on the PC
- [x] 2.3 Mod-on sweep: round pad with Square left stick off, the ramped keyboard, 14–22°, against BLiNX 1's curve

## 3. Mod-on sweep (Mac, `runs/ITEM/b2-on-round3`, `b2-on-kbd`)

Steady speed over a straight full push. The pad is round and Square left stick is off.

| angle | 0 | 10 | 14 | 16 | 18 | 20 | 22 | 25 | 30 | 40 | 44 | 45 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| BLiNX 1 | 1.00 | 1.00 | 1.00 | 1.067 | 1.086 | 1.107 | 1.131 | 1.172 | 1.258 | 1.509 | 1.65 | 1.69 |
| BLiNX 2 + FDM | 1.00 | 0.98 | 1.00 | 1.048 | 1.085 | 1.089 | 1.128 | 1.153 | 1.251 | 1.489 | 1.643 | 1.668 |

| tilt at 45° | 0.7 | 0.8 | 0.85 | 0.9 | 0.95 |
|---|---|---|---|---|---|
| BLiNX 1 | 0.50 | 0.81 | 1.043 | 1.294 | 1.524 |
| BLiNX 2 + FDM | 0.494 | 0.798 | 1.040 | 1.301 | 1.508 |

Keyboard (ramp 60 ms, Square left stick off): D gives 1.00, D+W gives 1.690, A gives 0.983, A+S gives 1.664. Before this change the keyboard diagonal was scaled by 1/√2 and gave about 0.98.

The measured values sit within 0.02 of BLiNX 1's. The gap is the live pad's cut to hundredths: the model with the cut predicts 1.064, 1.083, 1.105 and 1.128 at 16°, 18°, 20° and 22°. Two rows read 0.98 for the same reason, a read just under 1 that the cut takes to 0.99:

- At 10° the vertical axis is inside the deadzone, so only the horizontal axis counts.
- The keyboard's A reads -32768, which the pad read gives as -0.99998 and the cut as -0.99. Stock BLiNX 2 reads both the same way.

## 4. Creep check (Mac, `runs/ITEM/b2-creep2`, `b2-creep-off`)

The stick is held at (0.3, 0.3), inside the game's 0.4 and past BLiNX 1's 0.25, from the stage load onwards, with Square left stick off.

| phase | mod on | mod off |
|---|---|---|
| stage start: jingle, intro text boxes tapped through (before control, `0xAE73FC` 0) | drift 6.000 | drift 6.000 (the same spawn move) |
| play, 60 polls | slow walk, speed 0.0888, drift 2.59 | still |
| pause (`START/4p`, pause flag `0xAE73B4` 1), 60 polls | drift 0.000 | still |
| play after the pause, 40 polls | slow walk, drift 1.85 | still |

Nothing moves while the game ignores the stick. The slow walk in play is BLiNX 1's: (0.424 - 0.4) / 0.6 × 2.195 = 0.088. It also shows the pad-float guard passing on live walks. The mod's guard-miss line never fired in these runs.
