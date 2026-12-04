# Design: ao-shape-window

## The shape window

- `struct nv2a_ao_shape` holds the newest frame of one event count: its
  kinds (`why`), the depth draws by each event (`zd`) and `seen`, the
  `shape_clock` value as of it. `shape_clock` counts frames with events.
  `shape[c - 1]` covers a frame of c events, up to `NV2A_AO_EVENTS`.
- A shape counts while `shape_clock - seen < NV2A_AO_SHAPE_WIN` (256).
  That is 8.5 s at 30 fps, long enough for any cycle seen so far (12 on
  the Deck) and short enough that a scene left long ago does not steer
  the next one. A frame with no events does not advance the clock, so a
  pause keeps the window.
- A loading screen (no events and no samples) clears the shapes with the
  history and the last frame's state, as `ao-short-frame-fire` does.
- `floor` is the fewest events of any shape in the window. It is
  recomputed at each `frame_end`.

## Firing early on a remembered shape

`ends_like_shape` runs after `ends_like_prev` (the tests keep
their order), below the memo and only for the first pass:

- From the second event: a first chunk says nothing of the frame's
  length.
- The kinds so far equal the shape's, and the last chunk of depth draws
  (from the previous event to this one) is within a factor of two of the
  shape's last chunk, with `rearm_draws` of slack (`chunk_like`). On the
  Deck the 4-event frame's last chunk is 15 depth draws, while the longer
  frames are about 200 deep in a chunk by then.
- The candidate is a target that one of the last two frames ended on, as
  for the depth-draw test (an offscreen target drawn first must not take
  the first pass).
- No longer shape in the window matches the same prefix. Where a short
  frame is the start of a long one (the Mac hub's 4 and 3 equal chunks),
  nothing tells them apart, and an early pass on every long frame would
  cost a top-up each. Those frames keep the flip's fallback.

## The colour copies

`copy_here` asks the backend for a colour copy at:

- the event one short of the memo (as before);
- one under the floor;
- any count at or above the floor that the window saw.

The Deck's cave went 10, 8, 6 and then a first 5: two short of the memo,
no copy, no fallback. Copying at every event from the floor up would
cost seven copies a frame after 50 frames of 9 with 3s and 4s in the
window, so only seen counts are copied. Each backend keeps only the
newest copy (`s_ao_snap[0]`), so the fallback uses the colour from the
frame's last copied event.

`nv2a_ao_trig.snaps` counts the copies asked for. A backend can decline
one (no texture of the target's size), so the summary says `colour
copies asked`.

## ao_check

`python3 -m tools.ao_check LOG` reads `ao_frames` lines. A steady frame
has events (`ord > 0`) and a usable fit (`ok=1`). It is missed when it
has no pass (`ran=0`), no early fire (`at=0`) and no fallback (`fb=0`).
A frame with `ok=0` is skipped: the trigger never fires without a fit,
so that is not the trigger's miss.

## Cost

The review's replay counted 2.33 to 2.37 colour copies a frame on intro
and long9, where the first figures said 0.81 to 1.53. Both are right
over their own windows. The review's figure covers the replays' short,
dense segments of the 12-frame cycle: 496 copies in 213 frames and 197
in 83. The first figures are over every steady frame of the full traces.
A live run averages about 1.2 to 1.35 copies a frame: 6,922 in 6,001
frames on the Deck, and about 8,300 to 8,500 in 6,300 on Metal.

Frame time, AO on, base 3afdaf07 against 1d77ad9e, over AO frames (ord >
0, a fit, from flip 600), from the `[PB-PERF]` lines (`RECOMP_TRACE=flip`):

| Host | Run | wall ms mean (p95) | walk ms mean (p95) | missed |
|---|---|---|---|---|
| Deck, Proton D3D11, the user's config, PC-built exe | base `bench-logs/20261108-213252` | 33.67 (34.56) | 25.60 (29.71) | 17 |
| | tip `bench-logs/20261108-214009` | 33.42 (34.32) | 25.25 (29.44) | 0 |
| Mac Metal, 2x, 16:10, lock30, quiet | base, run 2 | 33.34 (33.58) | 15.56 (17.44) | 1 |
| | tip, run 2 | 33.34 (33.52) | 15.70 (17.35) | 0 |
| | base, run 3 | 33.34 (33.66) | 15.65 (17.45) | 1 |
| | tip, run 3 | 33.34 (33.46) | 15.51 (17.29) | 0 |

Mac run 1 overlapped a game session on the same Mac and is left out
(`runs/ao-flicker5/mac-ab/`). No figure moves by more than the run-to-run
spread, far from the 1.5x flag, so the copies are not capped. The test
bounds (3.2 in tasks.md) catch a later rise.
