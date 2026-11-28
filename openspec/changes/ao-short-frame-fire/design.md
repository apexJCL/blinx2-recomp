# Design

## Why not a longer memo

A longer memo window (16, or hold the low) would cover Stage 1's
period of 11. The cost: every frame above the low fires early and
needs a top-up. That is a pass more on most frames, about 2 ms at scale
2 on the PC and 6 ms on the Mac. Periods of 50 to 250 frames would still
fall outside it.

## Why not a better mask

The mask cannot tell "water drawn over 3D" from "HUD drawn over 3D" per
pixel. Both move the colour by more than the ramp. Any setting that keeps
the water's occlusion also darkens HUD edges.

## The rule

The trigger cannot see a frame's last event until the flip. It can
compare how the frame looks so far with how the last frame ended.

- **Tail of kinds.** Stage 1's long frames are `zzzzrz`, the short ones
  `zzzrz`. The shortest tail of the last frame that occurs nowhere else
  in it is `rz`. An event below the memo whose kinds so far end with
  `rz` is that frame's last chunk. When a tail is not unique (all `z`),
  this test does not fire.
- **Depth draws, only without a unique tail.** In the hub's frames, all
  events are `z` (`zzzz` against `zzz`), so no tail is unique. A short
  frame draws the same 3D in fewer chunks: `z467,z673,z835` against
  `z467,z672,z798,z824`. Its last event has at least the depth draws of
  the last frame's last event. A long frame can reach that number one
  event early when its last chunk is small or its 3D grew. Stage 1's
  last chunk is 13 draws: on the PC (flips 1479 and 4655) a short frame
  `z617,z1282,z1488,r1659,z1672` reached the long frame's `z1659` at its
  `r`. So this test runs only when the tail test cannot: there the
  tail test fires at the `z`, in one pass. Where it does fire early, the
  later events top it up: one pass more, never a frame with none.
- **Only on a shown target.** `zdraws` counts the current candidate's
  depth draws, and `prev_zd` the target the last frame ended on. A
  display-sized offscreen target drawn first can hold more than the shown
  one and would fire every frame there; the top-ups follow only the
  fired target, so the scene would get no AO. The depth-draw test
  therefore needs the candidate to be the target one of the last two
  frames ended on. A pointer check against the last frame alone never
  matches in BLiNX 2, whose shown target alternates between `@8313c000`
  and `@83268000`. A game that triple-buffers loses only the early fire
  in frames without a unique tail (they take the fallback, as before).
- Both tests apply only below the memo, and only for the first pass. A
  frame at the memo is unchanged.
- The last frame's state (`prev_why`, `prev_n`, `prev_zd`, `prev_rt`) is
  cleared with the history at a loading screen.
- An early first pass the backend declines is not counted as an early
  fire. If it ran at the event one short of the memo, which asks for no
  colour copy, the trigger asks for the copy then, so a frame that ends
  there still takes the flip's fallback.

## Cost

The A/B runs gave about +10 passes per 7,200 frames on Stage 1 (PC
5,641 → 5,927 passes in 6,001 → 6,301 frames; Mac 6,900 → 6,910 in
7,201), and the same passes in the hub. A frame that took the fallback
ran one masked pass, and it now runs one full pass, so the per-frame GPU
cost is unchanged (2.0 ms a pass on the PC at scale 2, 6.0 ms on the
Mac).

## What stays

The fallback handles a frame that really lost a chunk: fewer depth
draws and a tail seen elsewhere in the frame (the PC's lost chunk,
`test_lost_chunk`, and the Mac hub's 4/3 streaks, `test_mac_hub`). Its
mask still drops the occlusion under translucency there, but those
frames are now rare (1 to 3 per run).
