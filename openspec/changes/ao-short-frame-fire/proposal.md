# AO: fire short frames at their last event, not at the flip's fallback

## Why

After the tracker item, scene AO still flickered slightly in some areas on the
Deck. The ao_frames traces of Stage 1 (PC D3D11 and Mac
Metal, Deck settings) and of the story hub show the cause:

- A frame one event short of the memo comes every 10 to 250 frames.
  On the Deck's Stage 1 the period is about 11 frames, just past the
  memo's window of 8, so the memo never holds the short count and every
  short frame takes the flip's fallback.
- The fallback's mask keeps the occlusion only where the
  colour moved little since the copy. Anything translucent drawn after
  the copy and over the 3D (the water by Stage 1's channel, a full-screen
  dim) moves the colour past the ramp, so those pixels get no AO in the
  fallback frame and full AO in the frames around it: a blink. That
  matches the user's water hypothesis in part. Water does not break the
  AO depth, but it does break the fallback's colour mask.
- A frame two events short has no copy and gets no AO at all: 4 to 5 per
  run, at scene transitions.

A forced-fallback dump (`ao_fb_force`) of Stage 1 shows the same mask
on both backends. Metal flip 1402: 86.7% of pixels kept fully and 9.9%
dropped, mean ratio 0.9906. D3D11 flip 1404: 87.2% and 9.3%, mean ratio
0.9902.

## What changes

- **Toolkit, shared trigger (`nv2a_scene_ao.{h,c}`):** below the memo, an
  event fires the first pass when it looks like the last frame's end:
  - the kinds so far end with the shortest tail of the last frame's
    kinds that occurs nowhere else in it (Stage 1: `rz`); or
  - only when the last frame has no such tail (the hub's events are all
    `z`), the candidate has as many depth draws as the last frame had
    by its last event, its event has the last frame's last kind, and
    the candidate ended one of the last two frames. The hub's short
    frames draw the same 3D in fewer, larger chunks. The target check
    keeps a display-sized offscreen target drawn first (a reflection,
    Burnout 3's composited scene) from taking the first pass; two
    frames, because BLiNX 2's shown target alternates between two
    buffers.

  A frame that goes on after an early fire is topped up by its later
  events, as now. The fallback stays for what is left (a frame that
  really lost a chunk).
- `ao_fb_force` (debug): the memo one event high on every frame and the
  early fire off, so every frame at the low count is a fallback. This is
  a repro for the fallback's look. `ao_dump` also writes the copy
  (`snapfb`) for a fallback frame.
- The `ao` trace's summary counts the early fires.

## Impact

Measured by A/B runs at the Deck's settings (scale 2, 16:10, lock30;
tasks.md 4.2, 4.3):

- PC D3D11 Stage 1: fallbacks 38 → 1, misses 5 → 1.
- Mac Metal Stage 1 (deterministic): fallbacks 44 → 3, misses 5 → 1.
- Mac Metal hub (deterministic): fallbacks 0 → 0, misses 0 → 0.

The depth-draw test had no measured effect: the hub run took no
fallback before the change. It stays for a game whose frames have no
unique tail.

A steady count is unchanged on the shown target. In the first runs
(toolkit 16ca3684) the depth-draw test also ran where a tail exists and
fired about 5 times a run in mid-frame (a small last chunk, scene
transitions), each costing 1 to 5 extra passes; it also let a
display-sized offscreen target drawn first take every first pass. Both
are fixed by the order and the target check above: the rework's PC
Stage 1 trace (toolkit 8c37b96f) has 2 fallbacks, 1 miss, and 2
mid-frame early fires, both at scene changes. Goldens run with AO
off, so they are not affected.
