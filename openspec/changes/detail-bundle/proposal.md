## Why

In local split-screen co-op and versus, BLiNX 2 draws less than in single
player (apexJCL/blinx2-recomp#14): the stage 1-1 lighthouse is gone and the
cats drop to their low-detail models sooner. The review for the tracker item
(`notes/ITEM/findings.md`) found two cuts the game makes for split screen,
both meant for the console's half-height views:

- **Detail.** `gfx_lod_select` (`sub_0019A2C0`, 0x19A3F6) scales the screen
  radius by 0.6 (`[0x3DF020]`) with two or more views, and by 0.75 more
  (`[0x3DEE14]`) in scene 10 with three or four.
- **Draw distance.** With two or more views `stage_render` sets
  `cam_far_cull` (`[0x881080]`) and `cam_far` (`[0xA88498]`) to 400, or 300
  with three or four views. The draw-time model test `nj_model_cull_test`
  (`sub_0003B2D0`) then drops every model whose near side is past
  `cam_far`. Single player has no such test, only the projection's far
  plane at 3500.

Both feed game logic too: `sub_0003B750` runs the same test in the update
phase and stores the result for the off-screen counter (`sub_00143F80`), and
level 0 of the detail table is what that counter reads. So writing the
globals would change AI and despawns, and online co-op would
desync. A fix has to change only what is drawn.

The user decided (2026-12-23): no new visible mod or setting; the fix is part
of the existing `lod` mod; it acts by itself only when the player already
runs above stock (render scale > 1 and an aspect wider than 4:3), adapting to
those values, and stock stays exactly stock. LOD, draw distance and culling
(the Hor+ side planes) become one bundle with one menu entry and shared
inputs.

## What Changes

- **The `lod` mod becomes the bundle's one menu entry**, titled "Detail and
  draw distance". Its settings (`enable`, `follow_scale`, `distance`) and
  their keys are unchanged; the enable help says what split screen does.
- **A hidden mod, `lod_far`** (mod API v16 `XBOX_MOD_HIDDEN`, no descriptor,
  in `src/lod_scale.c`), always inited. It runs the bundle's frame (the only
  writer of the detail table) and a skip-capable hook on `sub_0003B2D0`
  (new hook slot in `game.toml` `[mods]`).
- **Split-screen detail**: with two or more views and the player above stock,
  thresholds 1..4 take back the game's split factor by a restore fraction
  (`stock * factor^restore / (scale * distance)`), so a character reaches
  each level where single player at the same settings would. Threshold 0 is
  never written. With the `lod` switch off the base is the stock table.
- **Split-screen draw distance**: the hook acts only on the draw-path call
  (return 0x3B711 in `sub_0003B5C0`), lifting the far test there (no far
  test at a restore of 1), and a second pre scales the split-screen sky
  dome's `nj_scale` call (return 0xE5A4B in `sub_000E58D0`) out to the same
  far limit, since the dome sized by `cam_far` would hide what the lift
  draws (design D3a, decided 2026-12-24). `sub_0003B750`, `sub_0003B5C0`
  and the globals are untouched.
- **Split views' side planes**: with a wide `display.aspect`, the same hook
  widens the split views' horizontal planes (h/w 240/640) by the Hor+
  factor, for drawing only. The main view keeps the existing `sub_0003B180`
  wrapper, which now takes its factor from the same function.
- **The restore fraction** is `min(1, scale - 1)` when the render scale is
  above 1 and the aspect wider than 4:3, else 0 (so 1 from 2x).
- **A/B switch**: `RECOMP_DEBUG=lod_split=off|on` (debug tier).

No toolkit change: the v16 API (hidden mods, `setting` on another mod's
descriptor, `active`, skip hooks) is enough.

## Capabilities

### Modified Capabilities
- `lod-scale`: the lod mod is the detail bundle's entry; split screen above
  stock takes back the game's detail and draw-distance cuts for drawing.

## Impact

- `src/lod_scale.{c,h}`, `src/lod_table.{c,h}`, `src/main.c` (mod table),
  `src/recomp_manual.c` (the Hor+ cull wrapper uses `lod_side_scale` and
  tells the hook which build is current), `game.toml` and
  `config/hook_functions.json` (the slot), `src/env/recomp_env_game.h` and
  `docs/env.md` (`lod_split`), `scripts/test_lod_scale.py`.
- Generated code: regenerated for the hook slot only (`sub_0003B2D0` becomes
  `sub_0003B2D0_gen` behind the slot).
- Stock (1x or 4:3, single player) is unchanged: the goldens are unaffected.
- Follow-ups: BLiNX 1 (hor-cull) and Auto Modellista (draw distance) have the
  same trio; versus (team mode 3) also has a spherical far test inside
  `sub_0003B5C0` that the hook cannot reach.
