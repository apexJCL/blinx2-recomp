# The oPos slice for the CPU vertex-shader runs

## Why

The tracker item put about 3 ms of a Deck frame on the snap_2d/Hor+ 2D scan in
`nv2a_aspect.c`, which runs the CPU vertex-shader interpreter
(`nv2a_vsh_run`) over sampled vertices of each 2D candidate batch. The
`[PB-COST]` profile (BLiNX 1 1-3, enhanced, Deck D3D11) shows a
smaller bound: the `aspect` and `px_aspect` stages are 0.34 and 0.27 ms a
flip, so the scan alone is at most about 0.45 ms. The larger CPU user of
the interpreter is `render.ao`'s depth sampling (`ao_sample`, 1.58 ms a
flip, about 1000 runs a flip).

Every one of these callers reads oPos alone, yet the interpreter runs the
whole program: the transform, and the colour, texture and fog outputs with
their inputs.

## What changes

- **Toolkit:** `nv2a_vsh_slice_pos` extracts the instructions oPos
  depends on; `nv2a_vsh_pos_prog` caches the slice by the program's words.
  The 2D scan, `batch_2d`, `screen_quad`, `flat` and both backends'
  `ao_sample` run the slice. The output is bit for bit the same, so frames
  are pixel-identical. Only the enhanced paths (Hor+, snap_2d, render.ao)
  call it; stock draws never run the interpreter.
- **`[PB-COST]`:** `slice_hit` and `slice_miss` per flip.
- **BLiNX 1:** the draw_distance help and its `docs/env.md` row name the
  frame cost (about 2 ms on the Deck at 1.5).

## Not done

- A result memo keyed on program, constants and the sampled inputs
  (tried first): the 2D quads' vertices change almost every frame, so it
  hit 2 to 18% of the time, and hashing the inputs made the aspect stage
  slower (0.077 to 0.14 ms on the Mac).
