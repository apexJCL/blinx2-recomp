# The executor's per-batch cost

## Why

In heavy scenes (the sweepers stretch of the h1 hands-on run),
the PC and the Deck draw about 7,000 to 8,000 batches a flip. The frame is
then bound by the pushbuffer walker, not the GPU. On the Deck the walk takes
25.9 ms a flip (3.25 µs a batch) and the kick wait 19.5 ms. On the PC the
walk takes 15.6 ms (2.24 µs a batch). The existing `[PB-PERF]` line splits
the walk only into draw, decode and flip, and 60 to 70% of each batch is in
"decode". So nobody knew where that time goes.

## What changes

- **Toolkit, trace (`RECOMP_TRACE=pb_cost`):** the per-stage line now also
  times the walker's own stages: method execution, checkpoints, the walk
  loop, clears, occlusion polls, reports, 2D blits, semaphore wakes and the
  flip stall in seven parts. It also gives the target-ownership hash's
  count, bytes and time. Every 300 flips a `[PB-COST-M]` line lists the
  costliest methods. Trace only: with the trace off, no stage is timed.
- **Toolkit, D3D11:** the index ring is bound once per bound-state filter
  generation, and each draw starts at its own first index. Before, every
  draw rebound the ring at a new offset.
- **Toolkit, Metal:** a per-encoder shadow of vertex buffer 0 and fragment
  textures and samplers 0 to 3. The ring stays bound and only its offset
  moves (`setVertexBufferOffset`). A texture or sampler that a batch shares
  with the one before is not set again.
- **cat `docs/env.md`:** the `pb_cost` row names the new stages and the
  method table.
- **Findings:** the measured breakdown per host, before and after, and the
  remaining limit for the h1 method's 250 s spot.

Out of scope, each recorded as a follow-up with its numbers:
- the occlusion settle wait (`d_poll`): it is a GPU sync that the game's
  semantics need;
- the async trace writer (async-log-writer D4): the h1 method's own traces
  cost about 2.8 ms a flip on the PC;
- a D3D11 shader-resource-view shadow to match Metal's texture shadow;
- the vertex-program method dispatch.

Stock rendering does not change. Both changes are bind elisions: the GPU
gets the same state for every draw.
