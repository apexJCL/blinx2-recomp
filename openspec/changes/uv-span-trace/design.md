# Design

## D1. What is measured: the continuous extent, not the floor

The spike sketched an InterlockedMin/Max of `floor(u)`, `floor(v)`. That
reads a texture drawn once over 0..1 as a span of 1 or 2, depending on
whether a sample lands on exactly 1.0, and one drawn over 0.3..1.3 as 2.
The trace instead keeps the coordinate's own extent in 1/64 steps:
`t = uv * tex_scale.xy` (the normalised coordinate, before the snap), and
`q = floor(t * 64) + 2^24`. The high slot stores `q + 1` (`q_hi`), the
low slot `q` (`q_lo`, as its complement, D2), and the decode is
`(q_hi - q_lo) / 64`. A draw over 0..1 reads about 1, and a floor drawn over
0..8 reads 8.

## D2. Every slot is a max

The trace buffer is cleared to 0 per draw, and 0 already means "no sample"
for the magnification slots. To keep that true, the highest of each axis is
stored as `max(q + 1)` and the lowest as `max(2^25 - q)`, its complement.
Both are greater than 0 for any coordinate the trace takes. A coordinate
with `|t| >= 2^18` (or NaN) is skipped: it is a far texgen coordinate, not a
repeat, and keeping it out keeps `q` inside 2^25.

## D3. Layout and sampling

Per draw: 4 magnification slots (as before), then 4 per stage (u high,
u low, v high, v low), so 20 uints (`NV2A_TEX_MAG_SLOTS`). The spans are
taken where the magnification is: at one 2x2 quad per 8x8 pixel tile, so
the cost stays that of the existing trace. Only true 2D stages take a span;
cube, 3D, bump-env and dot-product stages do not. Pre-transformed draws
already have their magnification from the vertices on the CPU, so their
spans come from the vertices' texel coordinates there too. Those come from
at most 64 triangles and are not stepped to 1/64.

A span is a lower bound. Only one 2x2 quad per 8x8 tile is sampled, so a
draw smaller than a tile can be missed, and up to about 7 pixels' worth of
coordinate is lost at each edge of a draw.

## D4. Per hash

The fold adds one reading per draw with both axes valid. Spans are kept in
quarter-octave bins from 2^-6 (72 bins) per axis, as the magnification is,
and the p90 is read from them. The sidecar writes the p90 and the max per
axis, and the draws. The span does not scale with the render scale or the
entry's upload scale: it is a count of repeats.

## D5. The CLI's classes

Per axis: **repeats** when the p90 is over 1.25; **once** when the max is at
or under 1.05; **mixed** otherwise. The margins absorb a model's UVs at 1.02
and the 1/64 steps. Kinds: `tile` (repeats on both), `strip-u` / `strip-v`
(repeats on one, once on the other), `once` (both), `mixed` (the rest).
Across scenes the inventory keeps the largest of each figure (as it does
the magnification) and adds the draws. The ranking is
`span_u * span_v * log10(10 + draws)`: the copies one draw shows, weighted
by how often it is drawn.

## D6. Backends

HLSL (`InterlockedMax` on the `RWBuffer<uint>`) and MSL
(`atomic_fetch_max_explicit`) emit the same helper, `mag_span`, called in
the quad branch. The CPU backend does not trace (unchanged). The split
tests check both texts; the tex_dump ctest checks the fold, the decode, the
vertex path and the sidecar keys.
