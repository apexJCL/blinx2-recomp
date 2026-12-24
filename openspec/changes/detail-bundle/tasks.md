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
