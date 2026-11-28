# Tasks

## 1. Shared layer (toolkit `feat/ao-scene-stage`)

- [x] 1.1 `src/kernel/nv2a_scene_ao.{h,c}`: trigger, memo, RANSAC fit,
      W mode, refusal, `wref`, pass constants, `ao_dump` parse, `forget`
      on a freed target; ctest `tests/nv2a_scene_ao`.
- [x] 1.2 Metal: `ShaderRead` depth only with `render.ao` on, the two
      passes, GPU time per pass in the `ao` trace.
- [x] 1.3 D3D11: typeless depth with a DSV and an SRV only with
      `render.ao` on, the two passes, timestamp queries.
- [x] 1.4 Keys `render.ao`, `_strength`, `_radius`, `_suited`; trace
      `ao`; debug `ao_view`, `ao_dump`; Render page rows; reset-statics
      rows; `docs/env.md` rows in cat.
- [x] 1.5 CPU backend: the keys are ignored; it builds.

## 2. Games

- [x] 2.1 JSRF (`jsrf` `feat/ao-suited`) and Auto Modellista (`automodellista`
      `feat/ao-suited`): `render.ao_suited = false`.

## 3. Measurements (has the frames)

Radius 20 to 24, strength 1.5, `ao_dump` of 40 frames in motion, `aodiff.py`
(ratio change per frame against the scene's luma change).

| Game | Backend | Fit | Frames occluded | GPU per pass | Temporal | Verdict |
|---|---|---|---|---|---|---|
| BLiNX 2 stage 1 | Metal 1x | conf 1.00 | 99%, 0.8% missed | 1.33 ms | stable | keep |
| BLiNX 2 stage 1 | D3D11 1x / 2x / 3x | conf 1.00 | 75% (menus refused), ~1.5% missed | 0.40 / 1.44 / 3.06 ms | stable | keep |
| BLiNX 2 Hor+ 16:9 | D3D11 2x | conf 1.00 | 77% | 1.95 ms | stable | keep |
| Burnout 3 race | Metal 1x | conf 1.00 (b = -0.5) | 49%, 44 missed | 1.31 to 1.58 ms | 0.89%/frame vs scene 3.8% | keep |
| QRS race | Metal 1x | W mode | 74%, 17 missed | 1.63 ms | 0.40%/frame vs scene 4.5% | keep |
| JSRF Dogenzaka | Metal 1x | refused in level (conf 0.50, two projections) | menus only | 1.15 ms | n/a | drop (cel-shaded, `ao_suited = false`) |

- [x] 3.1 D3D11 with AO on keeps the game's pace (32.8 flips/s off, 33.4 on);
      `present: 0/N mismatched`.
- [x] 3.2 Render scale 2 and 3, Hor+ 16:9: the radius covers the same
      share of the picture.

## 4. Gates

- [x] 4.1 Mac build, POSIX ctests 0 FAIL.
- [x] 4.2 PC D3D11 golden with AO off: attract and story pass-with-known,
      stage1 pass (toolkit 8744bdb7).
- [x] 4.2b BLiNX 2 Metal golden: attract, stage1 and story pass.
- [x] 4.3 BLiNX 1: build and works with `RECOMP_RENDER_AO=1` (Metal, 90 s attract:
      fit conf 1.00, 2209 passes at about 1.45 ms, menus refused, normal end).

## 5. Follow-ups

- [ ] 5.1 JSRF draws two projections per frame; a per-draw fit could serve
      it, but the art does not want AO.
- [ ] 5.2 The field of view is assumed (60 degrees vertical); a fit of the
      projection's x and y scale would make the radius exact.
- [ ] 5.3 Only program (vertex shader) draws are sampled for the depth fit:
      a Z-buffer frame drawn by fixed-function draws alone gets no fit, so
      AO stays off for it. A fixed-function sampler is a follow-up.
- [ ] 5.4 The menu's AO rows show on the CPU backend, where AO does nothing;
      the row note says so ("no effect on CPU"). A CPU AO pass is not planned.
