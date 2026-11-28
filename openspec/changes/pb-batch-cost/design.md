# Design

## D1. Measure the walker's own stages first

`[PB-PERF]` splits a flip into walk, draw and decode, where decode is the
walk minus the backend's on_draw and the flip. In the sweepers scene,
decode is 60 to 70% of a batch, and nothing showed what it contains. The
`pb_cost` trace (cycle-counter marks, scaled to ms at each flip) gets a
second set of stages, each timed on its own rather than chained, because
they nest in different ways:

- `d_exec`: every `nv2a_pb_exec_method` call, inclusive (draws and merge
  flushes included). `d_ckpt` is the checkpoint and `d_walk` the scan
  loop's own begin and end.
- Inside exec: `d_clear` (CLEAR_SURFACE), `d_poll` (the report settle's
  `on_poll`, which on D3D11 is the occlusion settle), `d_report`,
  `d_blit` (the 2D blit) and `d_wake` (the semaphore release's SpinWake).
- The flip stall in seven chained parts, from `f_head` to `f_tail`.
  `f_log` is the flip trace's own printing. Its mark falls after the line
  is printed, so it shows on the next flip's line.

`sum` still covers only the draw stages, so it compares with older lines.
Every 300 flips a `[PB-COST-M]` line lists the 12 methods with the most
inclusive time (`method ms/flip calls/flip`). With the trace off,
`nv2a_pb_cost_start()` returns 0 and every add is skipped, so the cost is
one load and one branch per site.

The instrumentation costs about 0.24 µs a batch on the PC (walk 1.98 against
2.23 µs a batch). So before and after are only compared with the trace on,
with the same trace keys.

## D2. What the breakdown says (heavy flips, 5,000 or more batches)

| per batch, µs | PC D3D11 (b7) | Deck Proton (b1) |
|---|---|---|
| batches a flip | 6,968 | 7,956 |
| walk | 2.244 | 3.250 |
| draw (on_draw) | 0.775 | 1.275 |
| decode (walk - draw - flip) | 1.313 | 1.860 |
| d_exec (inclusive) | 1.938 | 2.543 |
| d_poll (occlusion settle) | 0.185 | 0.400 |
| d_walk | 0.046 | 0.235 |
| f_log (trace printing) | 0.398 | 0.136 |
| f_present | 0.156 | 0.115 |
| streams | 0.150 | 0.220 |
| px_stages | 0.114 | 0.202 |
| ao | 0.090 | 0.153 |
| setup | 0.078 | 0.120 |
| bind | 0.073 | 0.112 |
| px_bind | 0.036 | 0.083 |
| ib | 0.051 | 0.028 |

The method table puts most of the inclusive time in a few methods.
SET_CULL_FACE_ENABLE (0x0308) flushes the pending draw merge, so it carries
the merged draws: 2.7 to 3.9 ms a flip on the Deck. Next come
SET_BEGIN_END (0x17FC; 6,000 to 10,000 calls a flip), FLIP_STALL,
the semaphore release (0x1D70; settle and wake) and SET_TEXTURE_OFFSET
(0x1B00). The rest is a long tail of state methods at under 0.1 µs each:
about 13 to 15 methods a batch.

Without the traces, the PC holds its 30 fps pacing step in the heavy scene
(p50 33.3 ms, p95 34.5). With them, p95 is about 35, and process CPU goes
from 50 to 67% up to 64 to 82%. The Deck runs in the 33 to 49 ms band and is
walker-bound: walk 25.9 ms and kick wait 19.5 ms a flip.

## D3. D3D11: bind the index ring once

`IASetIndexBuffer` went out every batch at a new offset. `ring_map` keeps
the indices 4-aligned, so the ring is bound at offset 0 under the
bound-state shadow (`s_sc.ib`), and each `DrawIndexed` starts at the
batch's first index (`s_ib_first`). This covers the main draw, the pixel
probe's redraw and the stream-out trace's draw. Something else that binds
an index buffer (the overlay) resets `s_sc_init`, as it does for the other
shadowed state. The context holds a reference to the bound buffer, so the
ring's pointer cannot come back as another buffer's while the shadow names
it.

## D4. Metal: per-encoder binding shadow

Metal takes the index buffer and offset with each draw, so there is no
index bind to drop. Each batch did set vertex buffer 0 (the ring at a new
offset) and four fragment textures and samplers. `s_bind` records what the
encoder `s_bind.enc` holds. When the serial matches, the ring's offset
moves with `setVertexBufferOffset`, and a texture or sampler equal to the
last one set is skipped. The sampler states are cached by key, so equal
state is the same pointer. The command buffer retains every bound
resource, so a compared pointer cannot be a freed object's address reused
while the encoder lives. The debug draw rebinds buffer 0 and clears the
shadow. `RECOMP_METAL_MEMO=0` turns it off along with the other memos.

## D5. Not done here, and why

- **D3D11 SRV shadow:** the runtime nulls an SRV on a render-target hazard
  behind the application's back, and there are 13 sites that release or
  unbind views. A shadow needs a full invalidation story. It is worth
  0.04 to 0.08 µs a batch (px_bind). This is recorded as a follow-up so the
  backends agree (Metal has its texture shadow).
- **Occlusion settle (`d_poll`):** 1.3 ms a flip on the PC and 3.2 on the
  Deck, inside its 8 ms budget. It waits for the GPU's query results, and
  the game reads them. Cutting it changes semantics.
- **The trace's own printing (`f_log`):** 2.8 ms a flip on the PC. This is
  the async-log-writer D4 that was deferred. Its reopen condition ("a
  high-rate trace perturbs its own measurement") is now shown. It is a
  follow-up, and also a caveat for the h1 method, which runs with
  `flip,pacing=all,d3d11_prof=all` plus the sampler.
- **Target-ownership hash:** 0.24 ms a flip. Not worth the risk.
- **Method dispatch:** `nv2a_pb_exec_method` runs debug-only checks
  (mlog, verbose, the surface trace) and the merge test on every method
  before its switch. Restructuring it is the next lever for the long tail,
  but it is a wide change to the walker. A follow-up, with these numbers.
- **More draw merging:** merging already exists (`merge_continues`). Widening
  it needs proof per method that the merged draw is the same. Out of scope.

## D6. Before and after (heavy flips, 5,000 or more batches, µs a batch)

Same scenario on each host (the Sweepers recording from boot), the same
trace keys before and after.

| host | run | walk | draw | decode | bind | px_bind | wall ms/flip |
|---|---|---|---|---|---|---|---|
| PC D3D11 | before (bb82f171) | 2.244 | 0.775 | 1.313 | 0.073 | 0.036 | 34.4 |
| PC D3D11 | after (890f7188) | 2.251 | 0.770 | 1.325 | 0.065 | | 34.5 |
| Deck Proton | before (bb82f171) | 3.250 | 1.275 | 1.860 | 0.112 | 0.083 | |
| Deck Proton | after (890f7188) | 3.266 | 1.360 | 1.769 | 0.107 | | |
| Metal | before (890f7188's Metal) | 2.536 | 0.599 | 0.793 | 0.050 | 0.054 | 33.84 |
| Metal | after (a7cea785) | 2.352 | 0.555 | 0.710 | 0.050 | 0.023 | 33.64 |

The index ring bound once on D3D11 is within noise on both D3D11 hosts:
`IASetIndexBuffer` was 0.05 µs a batch, and binds are cheap next to the
walker. On Metal the shadow cuts the fragment binds by more than half
(px_bind 0.054 to 0.023), and the walk drops by 7%. Part of that walk drop
is run-to-run noise (d_poll and setup also moved).

So the bind work this change can elide is small. Per-batch cost is in the
walker: `nv2a_pb_exec_method` at 13 to 15 methods a batch, the occlusion
settle (`d_poll`), the draw-side streams, px_stages and ao, and on a traced
run the trace's own printing. Those are the follow-ups in D5.

h1 method: the PC holds its 30 fps step untraced (p50 33.3 ms, p95 34.5).
The Deck stays walker-bound (walk 23 to 26 ms and kick wait 16 to 19 ms a
flip). That is the remaining limit, and this change does not move it.
Traced runs also add their own cost (f_log, about 2.8 ms a flip on the
PC).
