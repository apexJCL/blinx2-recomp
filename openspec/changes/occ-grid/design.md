# Design: occ_grid

## D1. Where the scale leaks in

The NV2A path snaps each vertex to 1/16 guest pixel (`trunc(p*16)/16` in
vs_pass and every program epilogue) before the host scale. For n whole:

- At an odd n, the middle host pixel of each n x n block has its centre on
  the guest centre.
- At an even n, the guest centres fall on host pixel corners. Moving the
  raster by +0.5 host pixel in x and y puts them on centres.
- The flat-tie shift (`nv2a_vp_tie_fill`, c[6]/c[7]) moves a tie by less
  than a host pixel and stays consistent with this. The jitter diagnosis
  in the spike removed it and found the same residual.

The fit runs on every batch on a whole-scaled target (counted or not), so
at even n everything the target holds is drawn half a host pixel right
and down. Left at that, every later read was off (review R1): a render
target sampled 1:1 landed on texel corners (a 50/50 blend that piles up
through glow chains and self-copies), and the rect snap (`nv2a_snap_uv`,
`nv2a_snap_uv2d`) took the stock blocks, 0.5/n off their centres. The
reads are registered instead, so each pass reads the texels it read
before and no picture is resampled:

- `nv2a_occ_grid_read_shift` gives a target's move (0.5 on an even whole
  n, else 0). A stage reading a render target or a depth buffer adds it
  in the texture's normalised units: x to `tex_scale.w` (hor+'s offset),
  y to the new `tex_oy`. The `rt_offset` key bit (now set at any scale
  above 1, not only under hor+) makes the shaders add both.
- The new `occ_sh` holds the batch's own move (the fit's), and the snaps
  take `pos - occ_sh`, so their blocks are the moved ones. The own-view
  band copy is not moved and binds a zero `occ_sh`.
- The guest's write-back boxes each guest pixel's own area: n + 1 host
  pixels an axis, the end ones half in (`nv2a_downscale_box32_grid`).
- What stays moved is the scanout: the window shows the frame half a host
  pixel (a quarter guest pixel at 2x) right and down. Undoing it would
  take the resample this avoids.

A pixel's value is then the stock picture evaluated half a host pixel
earlier, like a sub-pixel camera move, and a snapped 2D read is exactly
the stock one.

The fit is generic. From the NDC map it reads the host pixels per guest
pixel and the host position of guest 0, then computes the shift and the
block index. Hor+ padding falls out of the map, so no per-case code is
needed.

Left alone:

- a batch placed off the grid (a stretch, an aspect fill, a device-fitted
  target, unequal axes): its test is counted whole, as before;
- the own-view band copies (never counted; tests are never duplicated).

## D2. Which draws count on the grid

A test's bounding draw is eligible when it writes no colour and no depth,
has no alpha test and is not W-buffered. Any other draw inside a test is
counted whole.

It may write stencil, and BLiNX 2's flare tests do (REPLACE on z-pass,
seen in the review fixes). The grid's discards would leave that stencil
written on block centres alone, so Metal and D3D11 draw such a batch
twice: on the grid, counted, with its stencil writes masked off (the
depth-stencil state's write mask 0, the test unchanged), then whole with
the stock shader and its stencil writes, paused out of the count
(`nv2a_occ_pause`/`resume`, which the tracker item added for host passes). The
counted draw sees the stencil as it was, as the stock draw does. When
the report has no stretch left for the resume (`nv2a_occ_can_pause`), or
on GLES, the batch is counted whole. Excluding stencil writers outright,
as the review first asked, counted BLiNX 2's flare tests whole again:
the clip2 A/B at 2x went from 23 count diffs and 0 flips to 1001 and 80. The tracker's segments (`nv2a_occ_target_scale`) already
split one report's queries by scale, so a mixed report sums correctly.

GLES' boolean queries (ANY_SAMPLES) then answer 1x's question, and its
counting variant (SSBO atomics after the grid text's discard) counts 1x's
samples.

## D3. Two samples for cutouts

Mip LOD was the largest remaining error. Alpha-tested depth writers chose
a finer mip at n x, which moved the alpha-test coverage at guest centres:
80 diffs, 1 flip at 3x without the fix. The spike biased the whole
texture by +log2 n, which also blurred the visible foliage. The merged
form splits the two uses:

- The first run sits in its own block before the stock body. Every stage
  is sampled log2 n coarser:
  - MSL and GLSL: `pc.tex_bias` becomes `occ_tb`, which is
    `pc.tex_bias + log2 n`.
  - HLSL: `.Sample(` becomes `.SampleBias(…, occ_lo)`, and the hex
    gradients are scaled by 2^occ_lo.
  A 2D-snapped stage's gradients (`nv2a_snap_grad`) are the 1x render's
  already and keep the stage's own bias in both runs.
  The run ends with `occ_a = res.a`.
- The alpha test then reads `occ_a`; colour and depth come from the
  stock run.
- The emitters mark their fetch-and-combine span with comment markers, and
  `d3d8_combiners_alo_splice` copies it. One rewrite serves all three
  languages and the basic shaders (`d3d8_alo_from_text`).
- The tex_mag trace keeps its single run, because its atomics must not
  run twice.
- A batch the fit leaves alone (a stretch) keeps the stock alpha test, as
  it is not on the grid. The fit stops at n = 15, the key nibble's limit.

## D4. Netplay

`~det.occ_grid=1|0` is a soft info key (`~` keys are not compared). It is
1 when occ_grid is on and the backend's grid shader built (it builds at
the first batch); a failed build turns occ_grid off on that side, moves
and all, and sends 0.

- Both 1 and equal aspects: a mixed-scale session keeps the GPU answer
  (occ_bool as in every det session). A drawn-scale change before the
  first frame is covered, as under the fixed rule.
- Different aspects (phase B's `aspect_mixed`): the fixed rule stays,
  occ_grid or not. occ_grid counts the padded width, so the wider player
  sees a flare in its pads that the narrower one clips. The rule is
  `net_occ_session_rule(aspect_mixed || (scale_mixed && !occ_grid))`.
- A peer without occ_grid: phase A's `occ_fixed=visible` rule.

The change is small because coop-indep phase B also edits
`enhance_net.c`.

## D5. Default

The feature is on whenever render.scale > 1. The rule says opt-in, but
this exception was approved: the old count was wrong in a way the guest
sees.
