# Tasks

- [x] Hook `on_report_pending` on D3D11 and Metal; `nv2a_pb_exec_checkpoint_try`
- [x] Key `occ_ckpt_defer` (debug tier, read with `recomp_env_on`), env.md row
- [x] Review fixes:
  - [x] the fence tick in the deferred branch;
  - [x] a notify raise falls through to GET and the ack;
  - [x] GET moves to the oldest owed report;
  - [x] `held_kwords`;
  - [x] nits.
- [x] Pure rule `nv2a_ckpt_defer_asks` / `nv2a_ckpt_defers` with gr_notify
  cases for: off, nothing owed, pending, not pending, notify due
- [x] occ_reports case: an unflushed ask leaves the report pending, and the
  walk-end settle completes it within budget
- [x] Gates:
  - [x] posix ctests;
  - [x] cat pytest and ruff;
  - [x] Mac build;
  - [x] goldens with the key off and on, D3D11 and Metal (Mac);
  - [x] stage1 pacing A/B on the Linux/Proton host.
- [x] Second review:
  - [x] the scan's latch resets to the walk start (carried-over reports);
  - [x] pure `nv2a_ckpt_held_get` with gr_notify cases (lands at owed, held
    on a wrap, never behind the last GET, carried-over report);
  - [x] `held_kwords` documented as summed per deferred checkpoint;
  - [x] a notify due in the deferred branch keeps the stock order;
  - [x] Measured row from a4aeeb94;
  - [x] gates: posix ctests, Mac build, D3D11 golden with the key on.
- [x] Per-game A/B before any default change (proposal, Default):
  - [x] BLiNX 1 on the Deck, stage 1-3 at 1x and 2x;
  - [x] JSRF, SSX 3 and Auto Modellista: `deferred` > 0;
  - [x] Burnout 3 with `run_ahead=64`.
- [x] Follow-up D2: defer the semaphore release's write while a report is
  pending
