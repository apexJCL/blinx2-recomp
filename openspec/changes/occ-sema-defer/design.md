# Design: semaphore-release defer

## Where a release used to settle

`NV097_BACK_END_WRITE_SEMAPHORE_RELEASE` called `reports_settle()` and
then wrote the word, set `s_sema_last_*`, learned the fence shift and
called `xbox_SpinWake`. `reports_settle` waits up to `occ_settle_us` a
frame for the owed reports and writes them, stale when the budget runs
out.

## With `occ_sema_defer` on

At the release, `sema_release_defers(va, value)`:

1. asks nothing when the key is off, nothing is owed
   (`nv2a_sema_defer_asks`), the backend has no `on_report_pending`, or
   the queue is full;
2. otherwise calls `on_report_pending()` (the D3D11 hook signals the
   occlusion fence and flushes once per new batch of ends, then polls;
   Metal polls), and queues the release when one is still pending and
   there is room (`nv2a_sema_defers`).

A queued release still sets `s_sema_last_va` and `s_sema_last_value` and
runs `fence_shift_learn` at once: those follow the stream, and the
0x0310 pairing must see the release next to its fence word. Its memory
write and the SpinWake wait. A release that does not queue settles as
before; `reports_settle` drains the queue first, so its own write lands
after every earlier one.

`reports_settle` now ends with the drain: when the queue holds anything,
it writes each `(va, value)` in order (`nv2a_sema_queue_drain`), sets the
written value to the last one, and calls `xbox_SpinWake` once.

## Every settle point flushes

| Point | Path |
|---|---|
| walk end | `nv2a_pb_exec_walk_end` -> `reports_settle` |
| run-ahead checkpoint that settles | `nv2a_pb_exec_checkpoint(_try)` -> `reports_settle` |
| notify raise | `gr_raise_due` and `xbox_Nv2aGrNotify` -> `nv2a_pb_exec_checkpoint` |
| notify wait | `xbox_Nv2aGrNotify` -> `nv2a_pb_exec_sema_settle` before `gr_wait_free` |
| a release with nothing pending | `reports_settle` before its write |
| queue full | the release settles |

A deferring checkpoint (`occ_ckpt_defer`) holds GET at the oldest owed
report, which comes before every queued release, so the title never sees
GET pass a release whose word is not written. Queue non-empty implies a
report owed: only `reports_settle` clears `s_report_owed`, and it drains.

## Readers of the semaphore

- **The title's fence waits** read the word in memory. They wake on the
  drain's SpinWake. The walk never waits on the title mid-walk except at
  a notify, which flushes first, so a wait cannot deadlock against a
  queued word; at worst it waits until the walk end, the same bound as
  any word released late in a walk.
- **stop_salvage** (nv2a_pb_scan.c) runs after `nv2a_pb_exec_walk_end`,
  so the queue is empty and `s_report_owed` clear; its release writes at
  once. Its plausibility check reads `s_sema_last_value`, the stream's
  value, which stays right.
- **The fence mirror** (`fence_mirrors_tick`) runs at the top of the ack
  loop, between walks, with the queue empty. Its "same word" check uses
  `s_sema_last_va`, the address, unchanged by the queue.
- **PGRAPH 0x400B10** (`fence_completed`): with a registered mirror it
  reads the fence word in memory, so it follows the drain. Without one it
  read `s_sema_last_value`, which would claim a queued fence done; it now
  reads `nv2a_pb_exec_semaphore_written_value`, equal to the last value
  whenever the queue is empty (always with the key off).

## Bound

16 releases. stage1 releases about 21.5 a flip across several walks and
checkpoints; a full queue settles everything at once, so the bound costs
at most one stock-style settle per 16 releases.

## Not changed

The CPU backend writes reports at once and never owes one. The flip and
the checkpoint defer are untouched.
