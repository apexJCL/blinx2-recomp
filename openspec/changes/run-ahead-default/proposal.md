## Why

The tracker item profiled BLiNX 1's stage 1-3 on the Deck from the user's own pad
recording. Stock drops to 26-28 fps in the heavy half of the stage. The
walker takes 28-30 ms a frame, under the 33.3 ms budget, but the title
waits 24 ms of every 36-38 ms frame in the KickOff spin (`sub_00139240`),
and the walker sits idle 6-8 ms of it. The two are in lockstep: the walker
acks the KickOff flush only once it has caught up, so a frame costs the
title's work plus the walk.

That lockstep is not the console's. There the GPU acks the flush at once,
and what bounds the CPU is D3D's own MakeSpace (GET) and BlockOnTime (the
fence and its notify). The tracker item built that model behind
`RECOMP_DEBUG=run_ahead=N`, default off, and left the default to the tracker item.
On the same recording, run_ahead=64 holds 30.0 fps through the whole stage
(p95 33.6 ms), and the KickOff wait drops from 24 ms to 3 ms a frame.

## What changes

- `run_ahead` is on by default at depth 64, for every game (toolkit). That
  follows the DSP JIT precedent: on everywhere, and a game that breaks gets
  a game-level off and a follow-up item.
- `RECOMP_DEBUG=run_ahead=0` (or `=off`) is the old lockstep. A game turns
  it off for itself with `D(RUN_AHEAD, "0")` in `RECOMP_ENV_GAME_DEFAULTS`
  (the existing game-default hook; no new code).
- In the deterministic mode it stays off unless asked for. That mode's
  walker passes are granted by the guest ring, and its runs and traces
  were recorded with the lockstep.
- The parse moves to a pure helper, `nv2a_run_ahead_depth`, tested in
  `tests/gr_notify`.
- The env row in the toolkit's `recomp_env.h` and cat's `docs/env.md`.

## Impact

- toolkit: `src/kernel/nv2a_gr_notify.h`, `src/kernel/xbox_memory_layout.c`,
  `src/platform/recomp_env.h`, `tests/gr_notify/test_main.c`.
- cat: `docs/env.md` and this change.
- Every game's timing changes. The gate is the active pool's goldens: on the
  PC (D3D11 native) for BLiNX 1, BLiNX 2, JSRF, SSX 3, Auto Modellista and
  Burnout 3, on Metal and the Deck for BLiNX 1 and 2, plus a 30-minute
  BLiNX 2 soak on the Deck.
- Closes the default question. The tracker item (vblank jitter, the
  notify stall) stays open.
