# Walker merging under Hor+: fixed-function batches too

## Why

The tracker item asked for the walker's draw merging (`nv2a_merge`) to
keep working under Hor+ (`display.aspect`), so that BLiNX 1 keeps the
speed-up in widescreen. The per-batch aspect placement reads each batch's
own vertices, so a merged list could be placed differently from its
batches drawn one by one.

The tracker item (toolkit 4ad909fb) already covers program batches. At a batch's
END the walker asks the backend's `merge_placed` hook whether the batch
would be placed the same from any vertices: a settled 3D vertex program,
depth test on, no render target sampled. This is the first option the
item lists, joining a batch only when its aspect class allows it. Measured
on toolkit 13c00d1d, BLiNX 1's stage 2 snow (rd12, 2x) merges as well at
16:10 as at 4:3: 6.42 against 6.43 batches per draw on Metal, and 6.42 at
both aspects on D3D11 (see design). The speed-up the item asks for is
already there.

One gap is left. A fixed-function batch is asked with `program` 0, because
`ff_begin` swaps in its synthesised program only at the draw, after END.
Every backend answers no for program 0, so fixed-function batches never
merge under Hor+ or `render.snap_2d`, even settled 3D ones whose draws go
through the same gate as a title's program.

## What changes

- **Toolkit walker** (`nv2a_pb_exec.c`, `merge_on`): for a fixed-function
  batch that `ff_begin` would take (a composite matrix sent, `pb_vsh` and
  `pb_ff` on), put its synthesised program in place for the question,
  ask `merge_placed(1)`, then restore the stream's program. `ff_begin`
  gets a probe flag, so the question leaves the batch counters
  (`batches_ff`, `ff_too_long`) to the draw. A batch whose program does
  not fit is not held; the draw skips it, as before.
- **Interface comment** (`nv2a_pb_state.h`, `merge_placed`): `program` is
  1 for any batch that draws through a vertex program.
- **Backends**: no change. `metal_merge_placed` and `d3d11_merge_placed`
  already read the current vertex-program state, so both see the program
  the draw will use. The CPU backend has no hook and keeps building.
- **ctest `pb_draw_merge`**: fixed-function cases under Hor+.

Stock aspect with `snap_2d` off is untouched: there `merge_on` returns
before it reaches the hook.
