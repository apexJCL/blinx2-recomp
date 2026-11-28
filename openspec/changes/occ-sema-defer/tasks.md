# Tasks

- [x] Pure rule and queue in nv2a_gr_notify.h (`nv2a_sema_defer_asks`,
  `nv2a_sema_defers`, `nv2a_sema_queue_push`, `nv2a_sema_queue_drain`)
  with gr_notify cases: off, nothing owed, pending, landed, full queue,
  order and last value, bound
- [x] Release path: queue under the key; `fence_shift_learn` and
  `s_sema_last_*` immediate
- [x] `reports_settle` drains the queue after the reports, one SpinWake
- [x] Notify path flushes before waiting on the handler
  (`nv2a_pb_exec_sema_settle`)
- [x] PGRAPH 0x400B10 without a mirror follows the written value
- [x] Key `occ_sema_defer` (debug tier), env.md row, reset-statics rows
- [x] `[PB-SEMA]` counter line with the key on
- [x] Gates: posix ctests, Mac build, cat pytest and ruff
- [x] the Linux/Proton host D3D11 Proton stage1 A/B, 3+3, against `occ_ckpt_defer` alone:
  walk, settle, flips/s
- [x] BLiNX 2 goldens with the key off and on: D3D11 on the Linux/Proton host, Metal on
  the Mac

## Measured (2026-11-12)

The Linux/Proton host D3D11 under GE-Proton11-7, stage1 pacing, exe c9e19fe477b3
(toolkit 007d4e6a), 3+3 interleaved runs, PB-PERF means over flips
2000-2280. A is `occ_ckpt_defer`; B adds `occ_sema_defer`.

| run | walk ms | settle ms | flips/s |
|-----|---------|-----------|---------|
| A1  | 14.09   | 3.84      | 30.00   |
| A2  | 14.37   | 2.90      | 30.00   |
| A3  | 15.03   | 4.08      | 30.00   |
| B1  | 12.98   | 0.99      | 30.00   |
| B2  | 12.02   | 0.88      | 30.00   |
| B3  | 13.06   | 1.65      | 30.00   |
| A mean | 14.50 | 3.61     | 30.00   |
| B mean | 12.69 | 1.17     | 30.00   |

- Walk drops 1.81 ms a flip and settle 2.44 ms; the 0x1D70 release
  method falls out of the top costs (3.3-3.7 ms in A). Part of the
  settle moves to the notify flush (0x0100 rises from 0.37 to 0.68-1.14
  ms), as designed.
- Releases deferred per flip: mean 3.04-3.41, max 5. The 16-entry
  bound is never hit.
- Flips/s stays at 30.00 (vsync-locked), p50 interval 33.33 ms in both.
- Goldens pass with the key off and on: D3D11 on the Linux/Proton host (attract,
  stage1, story) and Metal on the Mac (attract, stage1, story; Metal
  stage1 defers a mean 1.86 releases a flip).
