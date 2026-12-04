# Design

## The three rules for a top-up pixel whose depth did not change

Write what was drawn there since the last pass as `C = (1-b)L + X`: `L` is
the colour the last pass left, `b` how much the new layer covers, `X` what
it adds. `F` is the occlusion the first pass applied, `occ` this pass's
map at the pixel.

- **Ratio (before):** multiply by `occ / t` (`t` the total so far). Right
  for a layer that modulates what is under it; leaves an opaque or
  translucent layer drawn over the occluded base unoccluded. Pool: 0.224
  off a one-pass frame.
- **Colour mask (chosen):** where the colour moved past the ramp, multiply
  by `occ`. Exact for `b = 1` (opaque replace); for a translucent layer it
  occludes the part under it twice, `(1-b)·F·occ·(1-occ)` darker. Pool:
  0.014 off (`test_comp_translucent`).
- **Delta (review M1):** with a replace blend write `C·filt + L·(r - filt)`.
  Exact for `b = 0` (additive glow, fog-add); for an over-blend it errs
  bright by `b·F·filt·(1-prev)`. Pool: 0.058 off. It needs a second render
  target state per backend (replace blend in place of the multiply).

The mask is the closest on the case that motivated the change (the water is
an over-blend), keeps the existing multiply blend on both backends, and
needs nothing the shaders do not already read. The delta does not fix the
HUD case either: it mixes the HUD with the scene under it. Both need the
flat gate.

## The flat gate

The mask cannot tell the water from a HUD quad: both keep the depth under
them and move the colour a lot. The review (H1) showed the shapes where a
HUD falls inside a top-up window (the memo firing at the HUD, BLiNX 2's 3D
portrait after it, JSRF's world split by a lone 2D draw). The backends know
each draw's depth test and blend, so the trigger records whether any colour
draw on the occluded target since the last pass was flat:

- depth test off, or depth func ALWAYS: the HUD, 2D, full-screen quads;
- a modulating blend (source DST_COLOR, destination SRC_COLOR): dims and
  multiply fog, which the ratio already handles exactly (review M3).

A flat window sends its top-up to the ratio on every pixel (mode 3), which
is the behaviour before this change. The cost: a depth-tested translucent
layer and a HUD in the same window take the ratio, so that frame keeps the
old error at the edge. In the pool pan this happened on 2 of 342 top-ups;
in the story hub all 8 top-ups were flat.

Depth-tested additive draws (a glow on geometry) are not flat. Where they
fall in a window they take the full map once over a pixel already occluded:
the double darkening of review M1, local to that draw. Gating them too
would lose the fix for every window that holds one. BLiNX 2's glow is a
screen-space bloom (a sum of taps over the frame, `glow.c`); in the story
hub every top-up was flat, so no crease there takes the full map twice
(tasks 4.4).

Equal-depth multipass (review M3): an opaque replace pass at the same depth
takes the full map, which is what one pass gives it. A modulating pass is
flat. Neither BLiNX 2's pool pan nor its hub shows a non-flat top-up over
such a pass.

## Copies and the post-pass copy

Per pass the backends now copy:

- the colour the pass leaves (`left`), after any non-fallback, non-view
  pass, for the next top-up of the frame;
- the colour now, before a non-flat top-up (and before a fallback, as
  before).

The review (M4) suggests dropping the post-pass copy on top-ups: a top-up
already reads the colour now, so it could write what it leaves (`cu·a`) to
a third target. Kept for now:

- It saves one copy per non-flat top-up only. A first pass reads no colour,
  so it still needs its post copy, and in the hub (every top-up flat) it
  saves nothing.
- It needs a second colour attachment with its own blend state on the comp
  draw, on both backends, and a ping-pong pair of `left` textures (a
  top-up cannot write the `left` it reads).
- The MRT write is itself a full-target write, so it saves the copy's read,
  about half its traffic.

The measured copies per occluded frame (tasks 4.5) are below two on the
pool and about one in the hub. If the Deck shows the copies matter, the
MRT form is the next step.

## Not changed

- The fallback and its mask: it already treats a large move as
  the HUD and keeps none of the occlusion there.
- The trigger's event and memo logic.
