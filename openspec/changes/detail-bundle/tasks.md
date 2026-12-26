Worktree `wt/ITEM-detail/cat` (`feat/detail-bundle` off cat `main`
0fdeb125). No toolkit change. Runs under `xbox-recomp/runs/ITEM/`. Mac jobs
under `lockf -t 3600 ~/.recomp-mac.lock`, `SDL_AUDIODRIVER=dummy`; Windows on
the PC (`BENCH_BUILD_HOST=bench host-win`), logged in `notes/benches.md`.

## 1. Bundle

- [x] 1.1 `src/lod_table.{c,h}`: the view count, restore fraction, split
  factor, split thresholds, side factor, far limit and cull test, pure C.
- [x] 1.2 `src/lod_scale.c`: `bundle_frame` (one table writer), the hidden
  `lod_far` mod with the `sub_0003B2D0` hook (D3, D4), the retitled
  descriptor, `RECOMP_DEBUG=lod_split`.
- [x] 1.3 `game.toml` `[mods]` slot for `0x0003B2D0` (no_st0), analyze and
  recomp; `src/main.c` mod table.
- [x] 1.4 `src/recomp_manual.c`: the Hor+ cull wrapper takes
  `lod_side_scale` and notes each build's argument.
- [x] 1.5 Env row `lod_split` (`recomp_env_game.h`, `docs/env.md`), the
  `RECOMP_LOD` row.
- [x] 1.6 `scripts/test_lod_scale.py`: the new maths, the cull test against
  the game's rule, the wiring.

- [x] 1.7 The dome (D3a, decided 2026-12-24): `lod_dome_scale`, the pre on
  `sub_0003FF50` from 0xE5A4B (`game.toml` slot, no_st0), the lift back in
  auto (only with the dome slot hooked), About text, tests.

## 2. Gates (tip with the dome)

- [x] 2.1 Mac build; `uv run pytest scripts` (446 pass); ruff.
- [x] 2.2 Metal goldens (stock), unchanged: attract, stage1, story pass.
- [x] 2.3 D3D11 goldens: the PC is on the Linux/Proton host since 2026-12-24 02:08, so
  they ran under Proton there (GE-Proton11-7, Mac cross-build exe, headless
  gamescope): attract, stage1, story pass. Native Windows at the PC's next
  Windows boot (no boot switch).

## 3. A/B (tip with the dome)

- [x] 3.1 Two players, stage 1-1, 2x 16:9, Metal, deterministic
  (`runs/ITEM/fin4-*`): auto draws the lighthouse island (top view) and
  the far cliff (bottom view) at host frame 03120, the Hor+ edge foliage and
  finer far LOD; off is stock.
- [x] 3.2 Stock check: 1x 4:3 lists no `lod_far` (`mods=none`), writes no
  table; off at 2x 16:9 draws the stock batches (7555 vs 7554 a flip).
- [x] 3.3 Frame cost, batches a flip over flips 2700-4700 (Metal): off 7555,
  auto 10150 (+34%); flips in 110 s 5308 vs 5153 (-3%, shared Mac).
  D3D11 under Proton on the Linux/Proton host (2P 1-1, 2x 16:9, 110 s): paced, off 31.6 /
  31.4 and auto 31.7 / 31.6 flips/s (the 30 fps cap holds); deterministic,
  off 28.5 / 28.6 and auto 28.1 / 28.1 flips/s (-1.5%), batches a flip over
  flips 2000-3000 5705 vs 6881 (+21%). Native Windows not measured.

## 4. Review fixes (review of db7c3be9)

- [x] 4.1 Rebased on cat main dab90e8a; env.md Debug count 170.
- [x] 4.2 D5 rewritten: the locked bundle inputs are required for co-op sync.
- [x] 4.3 The split views' widening follows the bundle gate (no widening and
  no `lod_far` at 1x); D4 records it.
- [x] 4.4 Dome at 0.98 x the far plane. Spot-checks, 2x 16:9, Metal,
  deterministic (`runs/ITEM/sp-*`): stage index 5 (2-1, temple) and 10
  (3-1, cave) are interiors with no dome in view, more far lights and
  detail in auto, no artefacts; the pitch route on 1-1 (RY pulses) barely
  raises the camera, and the sky and the far cliff show no clipping,
  flicker or bunched gradient. Cost note: on 3-1 auto drew 5148 -> 8994
  batches a flip (+75%, peak 22621) and the deterministic run made 3294
  flips in 100 s against 5449 (-40%), mostly geometry behind cave walls
  that the far cull used to drop.
- [x] 4.5 State hash A/B (2P 1-1, 2x 16:9, deterministic, off vs auto,
  `runs/ITEM/hd-*`): hashes match until the stage starts (poll 764) and
  differ from poll 765. RAM dumps at polls 766, 900, 2500 and 4200: the
  game-globals page 0xAE0000 and `cam_far` are identical at every dump;
  what differs is the LOD table (0x450B10, 25 bytes), the push and vertex
  buffers (0x960000-0x9B0000), 48-byte heap records that point into them,
  draw and sprite queues (0x8E5ED8, 0x8FA9CC, 0xAAF550), and matrix and
  effect scratch (0xA0491C, an 80-byte-stride array at 0xA7FCAE). Player
  positions and timers match in the frames.
- [x] 4.6 env.md cites `cat:src/lod_scale.c:272`; tests pin that line and
  both hooked calls in the generated code.
- [x] 4.7 D3 records why `sub_0003B3A0` is not lifted; the spec lists the
  Deck and native Windows follow-ups.
- [x] 4.8 Gates on the review tip: Mac build; `uv run pytest scripts` (456
  pass) and ruff; Metal stock goldens pass (attract, stage1, story); D3D11
  stock goldens under Proton on the Linux/Proton host pass (Mac cross-build exe, own
  headless gamescope on :1 with a holder ssh). Native Windows: next Windows
  boot.

## 5. The lift per view, where the dome draws (D3a)

- [x] 5.1 `lod_lift_view` and the dome bits (`[0xAE73B8]`), the log line,
  tests.
- [x] 5.2 Metal, 2P, 2x 16:9, deterministic, 100 s, batches a flip over
  flips 1500-3200 (`runs/ITEM/g5-*`), off -> auto:
  - 3-1 (cave, no dome): 5148 -> 5315 (+3%), flips 5562 -> 5403 (-2.9%);
  - 1-1 (dome in both views): 4657 -> 5600 (+20%), flips 4896 -> 4757
    (-2.8%); the lighthouse island and the far cliff still show;
  - 2-1 (temple; the game draws its split dome there too, so the lift
    stays): 5899 -> 7261 (+23%), flips 5240 -> 5030 (-4%).
  All inside the 25% flag.
- [x] 5.3 Metal stock goldens pass (attract, stage1, story).
- [x] 5.4 D3D11 under Proton on the Linux/Proton host (Mac cross-build exe, headless
  gamescope with a holder ssh): stock goldens pass (attract, stage1,
  story). Frame cost, 2P 2x 16:9, 110 s, batches a flip over flips
  1500-3000, off -> auto:
  - 3-1 paced: 31.6 -> 31.7 flips/s, 4693 -> 4860 (+4%); deterministic:
    30.0 -> 29.9 flips/s, 4716 -> 4846 (+3%);
  - 1-1 paced: 31.7 -> 31.7 flips/s, 4437 -> 5282 (+19%); deterministic:
    28.7 -> 28.2 flips/s (-1.7%), 4508 -> 5292 (+17%).
  The 30 fps cap holds everywhere. Native Windows: next Windows boot.

## 6. The split-screen level cap (D6, issue #14 follow-up)

- [x] 6.1 `lod_split_cap`, `lod_level`, `lod_lifted_cap`, `lod_radius_slot`
  (`src/lod_table.c`), the `gfx_lod_select` post hook `level_post` with its
  self-check, the hook slot `0x0019A2C0` (game.toml, `no_st0`), tests
  (the game's cap and lookup, the lifted cap, the radius slot, the frame
  lines in the generated body). Branch `fix/issue14-lod`.
- [x] 6.2 Metal, 2P 1-1 rot8, 2x 16:9, deterministic
  (`runs/issue14-lod/p2-auto` before, `p2-fix` after, `p1-auto` single
  player): at host frame 03120 only the cats change (1073 px); they show
  whiskers and the finer hands and feet. Log: `split level cap 3 lifted to
  5 (restore 1)`, no self-check failure. A probe (removed) logged scene 10,
  team mode 0, `P11` 2.08 in split and single player.
- [x] 6.3 State hash A/B on one build, the lift off (a worktree-only variant)
  vs on, plus `lod_split=off` (`runs/issue14-lod/hd-*`, dumps at polls
  766, 900, 2500): the game-globals page 0xAE0000 and `cam_far` identical
  in all three; the lift adds the level bytes (3 to 4, entity stride
  0x30C, and `0xCD26F4`), the cats' pose and bone data (0xCEF198,
  0xCF4D78, 0xD8C4A0-0xD97xxx), a draw-list count (0xE815BC) and render
  state. Host frames every 300 flips: identical to 2400, then differences
  only inside the cats' boxes (positions and HUD match).
- [x] 6.4 Gates: Mac build; `uv run pytest scripts` (460 pass) and ruff;
  Metal stock goldens pass (attract, stage1, story;
  `runs/issue14-lod/metal-golden.log`). D3D11 goldens (PC) and the Proton
  or Deck leg not run here: left to the merge round.
- [x] 6.5 Review follow-up (rebased on cat main 3e35ef3a, gen regenerated
  with the local CLI against toolkit b4d1150b):
  - the cap comes from the game's own view count `[0x4B2728]`;
  - the gen test also pins the `0x0019A2C0` hook slot;
  - outside the draw, the node matrices feed effects (`[0xADBBE8]` emitter
    records, `+0x48`, read by `sub_000521D0` and `sub_00061D60`;
    `sub_001759D0` spawns at nodes 61 and 84) and the player record's hand
    point `+0x1B0..+0x1B8` and axis `+0x1BC..+0x1C4` (node 58), which aim
    shots (`ent_player_gun_fire`) and the vacuum's grab query
    (`sub_0001B050`): a gameplay effect, accepted as such (design D6). The
    0xD28C08 ring is the afterimages, render only;
  - first replay (270 s, `runs/issue14-lod/fight-*`) drove port 0 only and
    peeked slot 2 instead of player 1 (0xCD3070, 0xC30 apart), so it
    covered player 0 alone: same positions at 8306 polls, same item pool and
    enemy list;
  - second replay (Metal, deterministic, both pads scripted with stick,
    X, B, A and the trigger, `runs/issue14-lod/both-*`, 2651 common polls):
    both players' positions identical at every poll; the item pool page
    0xB20000 (changing at nearly every poll) identical at every poll;
    player records differ only at `+0x2B4` and the hand point and axis
    (up to 1.97 units and 24.4 degrees for player 0, 0.66 units and 6.6
    degrees for player 1 at poll 2400); new render-side differences in an
    effect pool near player 1 (0xEC66xx) and draw matrices (0xB64xxx).
    Neither replay shows a shot or a grab that differs, but neither proves
    one was made, so the effect is bounded, not ruled out;
  - the game-globals page differs at single polls only in the host-timer
    words `0xAE71A4`, `0xAE7250` and `0xDE1410` (`sys_frame_update`'s
    performance-counter frame time, not read back as a value);
  - scale: a cat is about 13 units tall (node translations at poll 2400).
- [x] 6.6 Gates after the rebase: `uv run pytest scripts` and ruff; Mac
  build; Metal goldens pass (`runs/issue14-lod/metal-golden2.log`); D3D11
  native goldens on the PC (exe 568af838): attract and story pass, stage1
  failed once with a darker whole frame while the PC also ran a BLiNX 1
  build, then passed on a rerun with the same exe
  (`runs/issue14-lod/pc-golden.log`, `pc-golden-stage1b.log`).
  2P speed at 2x 16:9, rot8 script, lift off vs on, 100 s runs (fps.mode
  lock30, so these show no drop rather than headroom): Metal 29.97/29.89
  vs 29.97/29.99 gameplay flips/s, 4949-5172 vs 5380 draw batches a flip;
  D3D11 native 33.5/33.1 vs 33.5/33.5 flips/s, 5046-5069 vs 5270 batches
  (+4 to 9 %). Under the 25 % rule on both backends.

## Earlier (tip a3a9fb00, before the dome)

## 2. Gates

- [x] 2.1 Mac build; `uv run pytest scripts` (444 pass); ruff.
- [x] 2.2 Metal goldens (stock), unchanged: attract, stage1, story pass
  (cat a3a9fb00 on toolkit cfb51ec6).
- [x] 2.3 D3D11 goldens on native Windows (stock), unchanged: attract,
  stage1, story pass (PC build, same heads).

## 3. A/B

- [x] 3.1 Two players, stage 1-1, the lighthouse view, 2x 16:9, Metal:
  `lod_split=off` against auto; host-size frames (`runs/ITEM/fin2-*`,
  deterministic, frame-locked). Auto adds the foliage at the Hor+ edges of
  the split views and finer far LOD; the lighthouse island stays hidden by
  the dome (design D3a), shown by a debug-only probe (`runs/ITEM/probe`).
- [x] 3.2 Stock check: the same route at 1x 4:3 lists no `lod_far`
  (`mods=none`), writes no table, and draws the same batches as
  `lod_split=off` at 2x 16:9 (7554 vs 7555 a flip).
- [x] 3.3 Split-screen frame cost (Mac Metal, flips 2700-4700, batches a
  flip): off 7555, auto without the lift 8425 (+12%), with the lift 10122
  (+34%, no visible gain: D3a). Auto now leaves the lift to `lod_split=on`.
  Flips in 110 s (deterministic, shared Mac): 5239 / 5255 / 4943, no drop
  near the 25% flag. D3D11 frame cost not measured (goldens only).
