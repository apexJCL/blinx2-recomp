## Context

In the deterministic mode the scheduler grants the NV2A ack thread a pass
with every guest thread parked, and run-ahead is off, so each KickOff waits
for the whole walk of its segment: decode, draws and the backend's submit
(~54 ms a split-screen frame on the Deck). The walk has two
consumers. One is the title, which sees GET, the kick ack, semaphore
releases, report values, the PGRAPH clear-value mirror, the swap's notify,
frame counters, the flip hold and the pad's flip clock. The other is the
host GPU. With visibility results fixed (`occ_fixed=visible|hidden`,
`zpass_fixed`, a session's fixed rule), report values are written at
GET_REPORT with no query, so nothing the host GPU does reaches the title
except a backend write-back into guest memory.

The spike (toolkit `spike/det-pipeline` a6d998c6, 1fa82646)
split the walk along that line. This change makes it a feature: a config
key, the hand-off as a tested module, a guard for the render race, the
PacingFlip fix, and the gates.

## Decisions

### D1 The split (from the spike)

`nv2a_pb_scan_det` replaces `nv2a_pb_scan` on the ack thread's
deterministic passes. When the switch is on and `nv2a_pb_exec_pipe_ok()`
holds (Metal or D3D11, fixed results, no survey, no checkpoint), the walk in
the grant runs as `PIPE_LIGHT`. The executor's `pipe_light_method` does only
what the title sees, in stream order, with the same state a stock walk
would have. The scan copies every header and parameter word, without the
jumps, calls and returns. The pipe thread then runs the copy through the
full executor as `PIPE_FULL`, which skips everything the light half owns.
The two halves never run at once: every deterministic pass drains the pipe
first. Each half owns its state. The light half owns the semaphore and
report binds, the fence pairing, the flip hold and its clock. The render
half owns everything else, including the backend. GET is never lagged
(hung on a lagged GET).

Fallbacks to the stock walk: CPU and GLES backends (the CPU rasteriser
writes guest memory at every draw; GLES keeps its context on the ack
thread), `pb_scan`, run-ahead checkpoints, runs without fixed results, and
the first walks before the executor has chosen its backend.

### D2 The switch: `det.pipe`, config tier, off by default

`RECOMP_DET_PIPE` / config `det.pipe` (bool, default false) is a row of the
main table. `enhance.c` hands the config's value to `nv2a_pb_det_pipe_set`
before the guest starts, and a build without the enhance layer reads the
variable itself. It is read once, at the first deterministic walk. It is
not on the menu: it changes the walker's thread structure for a whole run,
and only the deterministic mode uses it. A netplay session does not turn it
on; whether sessions should is the user's call after this change.
Outside the deterministic mode the key does nothing. The spike's
`RECOMP_DEBUG=det_pipe` was never released and is gone.

### D3 The render race and its guard

The render half reads vertex arrays and textures after the guest has
resumed, and the guest has already seen the segment's fences pass. D3D's
resource Lock blocks only while the resource's fence is pending. A title
that rewrites a vertex buffer or a texture right after the fence passes
can therefore have its new bytes drawn. That is a render difference, not a
guest one. Indices and inline vertices are in the pushbuffer and are
copied with it.

Options weighed, all measured on the BLiNX 2 co-op replay
(`coop2p-split.pad`, Mac Metal, flips/s; Deck figures in D9):

| guard | what it does | Mac flips/s | guest hash |
|---|---|---|---|
| none (stock walk) | | 39.2 | reference |
| `off` | the spike: no guard | 44.6 | equal |
| `fence` | the grant waits until the pipe has passed the segment's last semaphore release | 38.8 | equal |
| `copy`, first cut | copy every draw's bytes each segment | 38.7 | equal |
| `copy`, fence-limited | only draws before the last fence (dropped: review) | 39.4-40.7 | equal |
| `copy` (chosen) | whole segment, textures once a flip, other reads wait for the grant | see D9 | equal |

- **Hold the fence values until the pipe passes them.** The title would see
  its fences later than in a stock walk. Guest state would then depend on
  the switch, and the stock-vs-pipe hash equality, which is the whole
  safety argument, would be gone. Rejected.
- **`fence`: a barrier at the last fence of the segment.** The ack thread
  waits inside the grant, with the guest still parked, until the pipe has
  run every word up to the segment's last semaphore release. It is correct
  for every kind of read, write-backs included. But BLiNX 2's D3D writes a
  fence in about 74% of its segments, and about 90% of the words come
  before the last one. The barrier then costs 9 ms a flip on the Mac and
  gives back the whole gain. It stays as an A/B arm.
- **Write detection by page protection.** Protect the pages the segment's
  draws read and make a guest write fault until the pipe has passed. This
  needs a fault handler over recompiled code on three OSes, and writes from
  host code into guest memory (a `read()` into a buffer) would return
  EFAULT rather than fault. Rejected.
- **`copy`: snapshot what a segment reads, and make every other read
  wait (chosen).** While the guest is parked, the light half's tracker
  (`nv2a_pipe_track.c`) mirrors the vertex array and texture registers from
  the stream. At each draw's `BEGIN_END(0)` it lists:
  - each enabled array over its index span since its registers last changed
    (the executor merges consecutive draws into one batch);
  - each enabled stage's texture extent (`nv2a_stage_decode`,
    `nv2a_tex_extent`, the cube extent) and its P8 palette.

  The ack thread then copies them into a shadow: a 4 GB reservation at the
  same offsets as guest memory, committed 64 KB at a time. It skips ranges
  outside guest memory. The arrays are copied at every hand-off, and a
  texture once a flip (`s_tex_flip`), because a backend reads it at its first
  bind in a flip and serves the rest from its cache. On the pipe thread
  (`nv2a_pb_pipe_read_base`):
  - each draw's arrays (`vtx_mem`) and each texture and palette
    (`tex_read_mem`) come from the shadow when it holds all of their bytes;
  - any read it does not hold waits until every guest thread is parked at
    the next grant, then reads guest memory. Rendering then never depends on
    when the pipe thread got there, and neither does what a write-back
    carries into guest memory (review finding, 0ab3d267);
  - the render-target alias check (is the title rewriting a target's
    memory?) hashes the frame buffers at every flip. Waiting there stalled
    the pipe about 12 times a flip on BLiNX 2, so when the copy lacks the
    surface the check is skipped instead and the target counts as not
    rewritten (`nv2a_pb_pipe_held_base`).

  Both backends read shadow + address exactly as they read guest memory +
  address, so the change to them is the base pointer. Copying at the
  hand-off was first done only for draws before the segment's last fence;
  the review showed that draws after it, and buffers recycled on a flip or
  notify, are exposed the same way, so the whole segment is copied.

  Deterministic, but different from a stock walk (and recorded in TASKS):
  - a title writing a frame buffer from the CPU (an FMV, a splash) keeps
    the GPU's stale target under det.pipe, and a later write-back can
    overwrite its bytes;
  - a texture evicted from the backend cache mid-flip, or read under a new
    key, is read again from the flip's earlier copy rather than from current
    guest memory. Textures listed before a segment's flip are copied for
    that segment only (`s_tex_pre`), never kept for the new flip.

`verify` copies as `copy` does. When the pipe ends a copy it then counts
the copied ranges the guest rewrote meanwhile: the race the guard
prevented. On the BLiNX 2 replay that count is 0. A first, coarse
finder (any write within 64 KB of a bound base) flagged hundreds; they were
neighbours, not drawn bytes. So this workload never hit the race, and the
guard is insurance for titles that do.

### D4 Write-backs: the position-aware gate

A backend write into guest memory on the pipe thread (Metal `write_back` and
`write_back_scaled`, D3D11 `blit_write_back`, `nv2a_pb_blit_guest`) calls
`nv2a_pb_pipe_guest_write`. Under `fence` or `all`, a write from a word
before the barrier lands during the grant's barrier wait, in the same
grant a stock walk would land it. Any other write waits for the next
drain. It never lands "whenever the ack thread happens to still be in its
wait", which would put it in either grant depending on timing
(`nv2a_pipe_sync_gate`, tests/pipe_sync). After a gated write the rest of
that copy reads guest memory, since the shadow no longer matches it.

Under `copy` there is no barrier, so a write-back lands a grant later than
in a stock walk. The read gate (D3) uses the same wait; a read that waited
does not turn the copy off for the rest of the segment, since the copy
still has the bytes a stock walk would read. That is deterministic (fixed by the stream), but a title
that reads the surface back between the two grants sees the old bytes. The
trace counts these writes (`gated`); the BLiNX 2 replay has none. Since
this is the one place where guest state can differ from the stock walk, a
session's handshake compares `det.pipe` as it will run (on Metal or D3D11
only), so both players run it or neither.

### D5 RECOMP_TRACE=pacing from the visible half

`xbox_PacingFlip` keeps walker-thread statics and its window report reads
the flip hold (`nv2a_pb_exec_flip_report`) and the calling thread's CPU time
(`xbox_Nv2aKickReport`). In the spike, the render half called it on the
pipe thread while the ack thread owned the hold. The visible half now calls
it at its FLIP_STALL on the ack thread. The render half adds its batch count
to `s_pipe_pacing_batches`, which the next visible flip takes, so the batch
column lags one segment. The flip interval is the one the title sees.

### D6 Backends

Metal and D3D11 are mirrored: the write-back gate at the same three sites,
`vtx_mem` in their vertex fetches (D3D11's packed fast path too), and
`tex_read_mem` in their texture decode, upload and bind. GLES and the CPU
rasteriser never split (D1). Their gap is recorded in TASKS: GLES would
need its context handed to the pipe thread.

### D7 state_hash_every (from the spike)

`state_hash_every=n` hashes only polls that are a multiple of n. Whole polls
are left out, never pages, so each kept line is the line a full run writes
and two logs compare line for line. The `.pages` delta then spans n polls.

### D7b Shutdown

`xbox_MemoryLayoutShutdown` calls `nv2a_pb_pipe_shutdown` after it stops the
ack thread. That stops the pipe first, which opens the gates, ends take and
drops later submits, then waits up to 2 s. If the thread did not end, guest
memory stays mapped (a leak at exit, not a crash).

### D8 Tests

- `tests/pipe_sync` (standalone, pthreads or Win32): the order of the
  hand-off, a barrier that returns once the pipe passed it and before the
  copy's end, gated writes landing in the barrier wait or the drain by
  position, and a 20000-copy stress with jitter on both threads. It runs
  clean under TSan and ASan+UBSan. A mutation that lets a write land
  whenever the barrier wait is open fails it.
- `tests/pipe_track` (links the runtime): range merge and contains, arrays
  over DRAW_ARRAYS and ARRAY_ELEMENT16/32, stride 0, inline draws,
  textures, palettes, disabled stages, registers that persist.
- `docs/reset-statics.md` rows for every new static.
- Det RAM hash equality, stock vs `det.pipe`, on every host (D9), plus a
  Mac host with a Deck joiner session with it on.
- Goldens with the key off and on for BLiNX 2, BLiNX 1, Breakdown and
  Shadow. The goldens run outside the deterministic mode, so "on" checks
  that the key changes nothing there.

### D9 Results

All runs are det replays of the merged 2P split-screen record
(`coop2p-split.pad`, coop-pacing seed saves, 8441 flips, visibility results
fixed). Each run hashes guest RAM at every pad poll. The hosts run
different settings (the Deck uses 16:10 and the texture pack), so state
logs are compared only within one host.

**Guest RAM hash: every det.pipe arm is byte-identical to that host's
stock.**

| Host | Build | Arms equal to stock |
|---|---|---|
| Mac Metal | toolkit 653947db | `copy` ×4 (also on 4d0932ee, b2bfca46), stock ×2 |
| Deck native | b2bfca46 (before the rebase) | `copy` ×2, `off`, stock ×2 |
| Deck Proton | 653947db | `copy`, `off` |
| PC native D3D11 | 653947db | `copy`, `off`, `verify` |

`off` matching stock on this record does not make it deterministic: it has
no guard against a write-back that lands on the race.

On the PC, `verify` counted 130 copied texture ranges, in 5 segments, that
the guest rewrote while the render half held them. The hash still matched
stock. So this record does expose the race, and the copy guard covers it.
The fence-limited copy that came before had counted 0, because it missed
those draws.

**Speed, flips/s, same host and same session, stock vs det.pipe:**

| Host | stock | `copy` | `off` (not deterministic) | copy, ms/flip (merge) | light walk, ms/flip |
|---|---|---|---|---|---|
| Mac Metal | 42.2 | 41.9 | 43.8-44.6 (noisy) | 0.46 (0.28) | 1.15 |
| Deck native | 22.9 | 21.9 | 27.5 | 3.04 (1.94) | 2.86 |
| Deck Proton | 21.1 | 20.8 | 27.4 | 2.43 (1.10) | 2.87 |
| PC D3D11 | 32.0 | 31.6 | 34.8 | 1.31 (0.74) | 2.05 |

Overlap alone (`off`) gains 9-30%. The deterministic guard gives all of it
back: the tracker in the light walk and the copy are serial work on the
ack thread while the guest is parked, about 6 ms a flip on the Deck. Next
to stock, det.pipe with `copy` is 1-4% slower on every host. It ships as
it is: opt-in, off by default, deterministic, and of no speed use yet. The
speed-up waits on making the light walk cheaper and the copy smaller
(TASKS follow-ups):
- an array copied once per buffer generation rather than per segment;
- the tracker folded into the light walk's own decode;
- the Deck's 1.9 ms merge, 7× the Mac's, explained.

The session check, the goldens and build-all are in tasks.md section 4 and
on the tracker item.
