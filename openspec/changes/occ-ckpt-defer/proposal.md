# Run-ahead checkpoints defer on a pending visibility result (opt-in)

## Why

Every run-ahead checkpoint (every 1024 words of a walk) settles the walk's
visibility reports before it moves GET or acks, as the walk end does. On
D3D11 under Proton the settle waits out the GPU's query latency mid-walk:
about 5 ms of a stage1 flip in BLiNX 2 (the tracker item's `settle`
bucket). `occ_settle_us=0` removes the wait (walk 14.0 to 10.0 ms) but
writes every report stale or visible, so the title reads counts that lag
or are wrong (the tracker item §1). The goldens do not catch that, so it is no way
to ship.

## What changes

- A new debug key `occ_ckpt_defer`, **off by default**. With it on, a
  checkpoint that owes reports asks the backend (new optional hook
  `on_report_pending`, on D3D11 and Metal) whether any is still on the GPU.
  The hook submits the queries without waiting. If one is still pending:
  - the checkpoint holds the walk's ack;
  - GET moves only up to the top-level word before the oldest owed
    GET_REPORT, so the title never passes a report before it is written.

  The next settle point settles the report with the usual budget: a later
  checkpoint, the notify raise, a semaphore release, the walk end or the
  flip.
- **A notify due never defers.** Its raise settles everything, so the
  checkpoint goes on as a settled one.
- **The run-ahead [PACING] line** gains `deferred` (checkpoints that held)
  and `held_kwords` (words GET was held short by, summed per deferred
  checkpoint, so a span held across several counts each time), so the hold
  can be measured.
- **The rule is a pure function** beside the ack rule
  (`nv2a_ckpt_defer_asks`, `nv2a_ckpt_defers`, and `nv2a_ckpt_held_get`
  for the GET). It has gr_notify cases
  and an occ_reports case.

## Default

The default stays off until the per-game A/B below passes. Turning it on
is a separate change.

1. **BLiNX 1 first:** on the Deck, stage 1-3 at 1x and 2x render scale,
   because the tracker item's KickOff lockstep showed there.
2. **JSRF, SSX 3 and Auto Modellista:** check that `deferred` > 0, to see
   whether they owe reports at checkpoints at all. Then pacing and goldens
   where they have them.
3. **Burnout 3:** with `run_ahead=64`.
4. **BLiNX 2:** stage1 pacing A/B and goldens on D3D11 and Metal (done in
   the tracker item).

## Impact

- **Toolkit:** nv2a_pb_exec.c, nv2a_pb_scan.c, nv2a_gr_notify.h,
  nv2a_pb_state.h, xbox_memory_layout.c, nv2a_pb_d3d11.c, nv2a_pb_metal.m,
  recomp_env.h, tests gr_notify and occ_reports.
- **Cat:** docs/env.md.
- **Stock behaviour:** unchanged with the key unset.
