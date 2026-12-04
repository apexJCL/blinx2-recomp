# AO: a top-up occludes what was drawn since its last pass without depth writes

## Why

At the BLiNX 2 1-1 pool, scene AO flickered at the water's edge while the
camera panned (on the Deck and on the PC). The water is drawn
without depth writes after the frame's last depth chunk. As the camera
moves, the frame shape moves between five events and six or more:

- On a one-pass frame the memoised pass lands after the water, so the
  water takes the full map.
- On a multi-pass frame the first pass lands before the water and a
  top-up follows. The top-up sees the depth unchanged under the water and
  keeps the ratio rule (the map over what the last pass already took),
  which is about 1 there, so the water is left unoccluded.

The edge band steps by about 4 grey levels with the frame shape alone, the
camera and the floor unchanged (`runs/ao-edge/edge-measure.txt`).

## What changes

- **Toolkit, both GPU backends (`nv2a_pb_d3d11.c`, `nv2a_pb_metal.m`,
  `nv2a_scene_ao_shaders.h`):** each pass that is not a fallback or a view
  pass copies the colour it leaves (`left`). A top-up copies the colour
  now and compares the two. Where the depth is unchanged but the colour
  moved by more than the mask range (0.02 to 0.06 a channel,
  `NV2A_AO_TOP_LO`/`HI`), the pixel takes this pass's full map instead of
  the ratio, so content drawn since without depth writes gets what a
  one-pass frame gives it.
- **Shared trigger (`nv2a_scene_ao.{h,c}`): the flat gate.** The backends
  report each colour draw on the occluded target (`nv2a_ao_drew`). A draw
  is flat when it does not test depth, tests it with ALWAYS, or blends
  by modulating (a DST_COLOR source or SRC_COLOR destination factor):
  the HUD, 2D, full-screen glows, fog and dims. A top-up whose window held
  a flat draw keeps the ratio everywhere (shader mode 3) and reads no
  colour copy, as before the change. A dropped top-up hands its window on.
- **CPU model (`nv2a_ao_comp_px`):** the same rule; `top` 2 is the flat
  top-up.
- **Trace:** the `ao` summary counts flat top-ups; `ao_frames` marks a
  flat top-up `+` in `ev=` (a pass is `*`).
- Turning `ao_view` off after a view pass no longer lets the next top-up
  read an old `left` copy: a view pass drops it.

## Impact

- AO is opt-in (`render.ao`) and goldens run with it off: stock is
  unchanged, and AO off adds no copy or draw report.
- The pool edge (PC D3D11, camera still, Deck settings): the step between
  one-pass and multi-pass flips goes from +4.0 to -1.4 grey levels
  (`edge-measure.txt`, M2 row). The rest is the mask's double darkening
  of a translucent layer (design).
- The story hub: on the PC every top-up is flat (8 of 8) and changes no
  pixel outside new depth; on Metal the 56 top-ups fall in windows of 3D
  chunks only (tasks 4.3, 4.4).
- Cost: one full-target colour copy per non-fallback pass and one more per
  non-flat top-up: 1.7 per occluded frame on the pool pan, about 1 in the
  hub. At render scale 3 on the PC the frame holds lock30 (tasks 4.5).
- The Deck measurement waits for the Deck (the user stopped Deck use on
  2026-11-08); it is a follow-up (tasks 4.7).
