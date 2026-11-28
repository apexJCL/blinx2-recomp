# The repeat span in the texture trace

## Why

The tiling spike needs to tell the textures the game draws
repeating (floors, walls, ground joints) from those it draws once
(props, signs, faces). The address mode cannot tell them apart: 570 of the
573 world textures the trace saw are WRAP, a UV-unwrapped prop's as much as
a floor's. The 3,978 world textures no trace saw are padded as wrap,
and nothing says whether that is right. What does tell them apart
is how many repeats of the texture one draw covers, per axis, since a joint
strip repeats along u and is drawn once along v.

## What changes

- **Toolkit (`RECOMP_TRACE=tex_mag`):** the magnification trace (
  texture-upscale D14) also records, per draw and stage, the extent of the
  normalised texture coordinate the draw sampled, on u and on v. Both GPU
  backends do this (HLSL and MSL), plus the vertex path for pre-transformed
  draws. The per-draw buffer grows from 4 to 20 uints. Trace only: with
  the trace off, the shader, the buffers and the frame stay the same.
- **Sidecar:** `uv_span_u` and `uv_span_v` (the span nine draws in ten
  stay at or under), `uv_span_u_max`, `uv_span_v_max` and `uv_span_draws`
  per hash.
- **CLI (`xbr enhance textures inventory --tiles`):** the inventory carries
  the spans (the largest over scenes) and classifies each traced entry per
  axis (repeats, once, mixed) and by kind (tile, strip-u, strip-v, once,
  mixed). It prints the counts by class and the tiles and strips ranked by
  how visibly they repeat.
- **Report:** whether the data answers the tracker item's question (the fallback for
  untraced world textures).

Not in scope: changing the padding or any rule from the spans,
and hex-tile sampling (which will add to the same shaders; the
trace code stays in its own helper so the two don't tangle).
