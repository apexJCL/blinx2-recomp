# [PB-PERF]: the occlusion settle wait as its own bucket

## Why

The tracker item found that `decode` in the `[PB-PERF]` line holds the occlusion
settle's wait for the GPU. Every 1024 words a run-ahead checkpoint calls
`nv2a_pb_exec_checkpoint`, which runs `reports_settle`, the backend's
`on_poll`, `nv2a_occ_settle` and its `occ_wait`. The wait lasts up to
`occ_settle_us` (8 ms a frame): D3D11 spins on a fence, Metal sleeps on a
condition variable. `decode` is computed as walk − draw − present, so the
wait is counted there. A change that submits sooner and waits longer then
reads as slower decode. That misled the merge A/B.

## What changes

- **Toolkit, shared code only.** `nv2a_backend_common.c` keeps
  `nv2a_occ_wait_us`, the total every tracker has waited in its settles.
  It is the sum of each tracker's `settle_wait_us`, and nothing new is
  measured. The executor reads it on both sides of the backend's `on_poll`
  in `reports_settle` and adds the difference to the flip's `settle`. This
  happens at the end of each walk, at each run-ahead checkpoint and before
  a semaphore release that follows a report, so D3D11 and Metal both
  report it with no backend code. It costs no clock read, only one load
  before and one after.
- **`[PB-PERF]`** gets ` settle S` as the last field. `decode` becomes
  walk − draw − present − settle. Every earlier field keeps its place and
  format, so the regex in `tools/prof/prof_buckets.py`, the CLI's bench
  tests and the key/value parsers in `notes/ITEM/` still match.
- **`[PB-COST]`** (`RECOMP_TRACE=pb_cost`) gets ` d_settle S` as the last
  field: the same wait, which is part of `d_poll` and so of `d_walk`,
  `d_ckpt` or `d_exec`.
- **`prof_buckets.py`** reads the optional `settle` and prints it in the
  medians. Older logs read 0.

The settle at the flip (`nv2a_occ_flip` in `on_flip`) stays in `present`,
where it ran before. Nothing changes in behaviour: no wait, poll or report
moves.

## Not in scope

- Splitting the flip-time settle out of `present`.
- Any cat code: cat's `scripts/` have no `[PB-PERF]` parser.
