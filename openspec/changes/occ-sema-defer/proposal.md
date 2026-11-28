# Semaphore releases queue behind a pending visibility result (opt-in)

## Why

`occ_ckpt_defer` stopped the run-ahead checkpoints from waiting
out the GPU's query latency mid-walk. Most of the D3D11 settle then moved
into the semaphore-release settles: BLiNX 2 stage1 under Proton releases
about 21.5 fences a flip, and each one that follows a GET_REPORT settles
the reports before it writes, with the usual `occ_settle_us` budget.
Baseline with the checkpoint defer on: settle 3.78 ms, walk 15.33 ms a
flip. `occ_settle_us=0` (the upper bound, not shippable) saves about
4 ms of walk.

The settle at the release keeps an order the console has: the GPU writes
the semaphore only after the earlier query has completed. It keeps that
order by stopping the walk, where the console stops only the write.

## What changes

- A new debug key `occ_sema_defer`, **off by default**. With it on, a
  semaphore release that owes reports asks the backend through
  `on_report_pending` (the hook `occ_ckpt_defer` added on D3D11 and
  Metal), which waits for nothing. If one is still on the GPU, the
  release's write `(va, value)` and its SpinWake go into a queue of up to
  16 releases instead of settling, and the walk decodes on.
- **The next settle flushes the queue**, in release order, right after it
  has written the reports: a run-ahead checkpoint that settles, the
  notify raise, the walk end, or a later release that finds nothing
  pending. One SpinWake follows the drain.
- **No reader can wait on a queued word for good:** the walk end always
  flushes, and the notify path flushes before the walk waits on the
  title's handler. A full queue settles everything at once, as before.
- **The stream-side state stays immediate:** `fence_shift_learn`,
  `s_sema_last_*` and the release count. PGRAPH 0x400B10 without a
  registered fence mirror follows the value in memory instead
  (`nv2a_pb_exec_semaphore_written_value`), so the register never says a
  queued fence has completed.
- **`[PB-SEMA] flip N deferred M`** counts the queued releases per flip,
  on its own line so `[PB-PERF]` keeps its fields. Printed only with the
  key on.
- **The rule and the queue are pure inlines** in nv2a_gr_notify.h
  (`nv2a_sema_defer_asks`, `nv2a_sema_defers`, `nv2a_sema_queue_push`,
  `nv2a_sema_queue_drain`) with gr_notify cases.

## Impact

- **Toolkit:** nv2a_gr_notify.h, nv2a_pb_exec.c, xbox_memory_layout.c,
  recomp_env.h, docs/reset-statics.md, tests/gr_notify.
- **Cat:** docs/env.md.
- **Stock behaviour:** unchanged with the key unset. The queue stays
  empty, the written value equals the last value, and the new settle
  call in the notify path does nothing.
