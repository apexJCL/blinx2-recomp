# Design

## D1. Where the pass runs: the last scene event of the frame

The pass must run after the last 3D draw and before the first HUD draw,
on the target the 3D went to. The walker sees each draw's target, whether
it tests and writes depth, and which textures it samples. The trigger
(`nv2a_ao_draw`, `nv2a_ao_flip`) keeps:

- a **candidate**: a target shaped like the shown frame (aspect within 5%,
  at least 3/4 of its width), drawn with depth test and depth write;
- **armed** once the candidate took 16 depth-writing draws (a real pass;
  the tracker item found a lone 3D HUD widget or a menu backdrop takes a handful),
  and again after 8 more following an event;
- an **event** when an armed candidate is left: a draw to another target,
  a draw without depth write or test (2D, a HUD, a particle layer), a draw
  that samples the candidate (a post-process), or the flip.

A frame can have several events (a world chunk, a transparent layer, the
world again). The trigger counts them and fires at the event whose number
matched the frame's last event in the previous frame (the memo). If the
count changes, the flip fires an armed candidate that has not fired yet,
so a frame is at most one event late, never skipped twice. Nothing in it
names a game.

Rejected: a fixed draw index or a game address (per-game code); the first
2D draw after 3D (JSRF draws 2D effects between world passes); at the
present (the HUD is already there).

## D2. The depth model: a fit, not a constant

The pass needs view depth from the stored depth value. The games use
three projections: a standard D3D one (d = A + B/w), a W-buffer (d = w /
zmax), and, in JSRF, two projections in one frame. The walker already
transforms vertices for its own bounds, so for each draw on the candidate
a reservoir of 256 vertices keeps (d, 1/w).

At the frame's end, `nv2a_ao_frame_end`:

- W-buffer when most of the frame's draws ask for it: no fit, w = d * zmax;
- else RANSAC (96 two-point models, tolerance 3e-4 of the range), then
  least squares on the inliers. The fit is accepted at an inlier share of
  0.6 or more, with B < 0 and A > 0;
- a refused fit turns AO off for the next frame (no pass rather than a
  wrong one); a frame with no samples (a loading screen) keeps the last.

The scene depth `wref` is the 90th percentile of the sampled w, smoothed
(0.9 / 0.1) so the distance fade does not breathe.

The fit of frame N is used in frame N+1: the samples are only complete at
the flip. A camera cut uses the previous projection for one frame;
projections rarely change between frames.

## D3. The passes

Pass 1 (`ao_fs`, R8 target at the 3D target's host size):

- view position from depth and the fit, with an assumed 60 degree
  vertical field (tany = tan 30) and the target's aspect;
- the normal from the nearer neighbour on each axis (no halo across a
  silhouette);
- 8 directions x 3 steps of a horizon test (HBAO-like), each sample
  weighted by `saturate(cos - 0.1)` and a falloff over a world radius that
  projects to the screen-constant radius;
- rotation and step jitter from a 4 x 4 Bayer cell, the same every frame:
  no temporal noise to flicker;
- faded out between 0.6 and 1.2 times `wref`, where a 24-bit buffer is too
  coarse.

Pass 2 (`ao_comp_fs`) draws over the 3D target with a multiply blend and
an RGB write mask: a 4 x 4 window (cancels the Bayer pattern), each tap
weighted by its depth's closeness to the centre's (bilateral, edges do
not bleed).

The radius is in 480-line guest pixels times the target's height over 480
times the render scale, so it covers the same share of the picture at any
scale and under Hor+ (which widens the target, not its height).

Nothing samples through a sampler: integer loads clamped to the target,
exact at every render scale.

Rejected: MXAO (licence, size); GTAO (more cost for these low-poly scenes);
temporal accumulation (needs motion vectors the games do not give).

## D4. Backends

- **Metal:** the depth texture gets `ShaderRead` only when `render.ao` is
  on (it can cost lossless compression). A buffer made before the option
  was turned on is remade at its next use (fresh: the pass clears it).
  The passes run between encoders; the next draw on the target opens one
  that loads.
- **D3D11:** with `render.ao` on, the depth texture is
  `R32G8X24_TYPELESS` with a `D32_FLOAT_S8X24_UINT` DSV and an
  `R32_FLOAT_X8X24_TYPELESS` SRV. The pass unbinds the DSV, draws, nulls
  the SRVs and bumps the state generation so the next draw rebinds.
- Both read the trigger in their draw hook before the draw is recorded,
  and at the flip after the debug present.
- The `ao` trace adds GPU time per pass: Metal from a separate command
  buffer's GPU start and end, D3D11 from timestamp queries read without a
  flush.

## D5. Keys and the menu

- `render.ao` (bool, default false), `render.ao_strength` (0..2, default
  1.5), `render.ao_radius` (2..32, default 20); env
  `RECOMP_RENDER_AO`, `_STRENGTH`, `_RADIUS`. Live from the Render page.
- `render.ao_suited` (bool, default true): a game sets it false in its
  `config.default.toml` where the art does not suit AO (cel-shaded). The
  menu row then says so; the option still works, and the default is off
  as everywhere.
- Debug: `ao_view` (the occlusion in place of the scene), `ao_dump`
  (frames before and after, and the trigger state, for the temporal
  check). Trace: `ao`.

## D6. Measurements

See tasks.md section 3 and the comments for frames, costs and
verdicts. In short: one pass costs about 1.3 to 1.6 ms on Metal at 1x
(Apple silicon), and 0.4 ms at 1x, 1.4 ms at 2x and 3.1 ms at 3x on
D3D11 (the PC). The fit is exact on BLiNX 2 and Burnout 3, W mode
serves QRS, and JSRF is refused in level. The occlusion changes
frame to frame far less than the scene does: no flicker.
