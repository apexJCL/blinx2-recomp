## Why

Online co-op runs the deterministic mode, and on the Steam Deck it spends
about 54 ms a split-screen frame: with run-ahead off in the mode,
every KickOff waits for a whole synchronous pushbuffer walk done with the
guest parked, so the title's time, the walk's (decode and draw, 9-16 ms a
flip) and the backend's submit add up one after the other. No thread is
saturated.

The spike (toolkit `spike/det-pipeline` 1fa82646) showed that with
the visibility results fixed (`occ_fixed`, `zpass_fixed`, a session's fixed
rule) only a small part of a walk is visible to the title. It ran that part
inside the grant and the rest (the draws and the present) on a pipe thread
while the guest ran on. The RAM hashes were byte-identical to the stock walk
on Mac Metal, Deck native and Deck Proton, a Mac-Deck session stayed in step,
and the Deck gained 16-40% fps. The user accepted the spike on 2026-12-26 and
asked for a proper feature: fleshed out, tested, and run against the goldens
of our games.

The spike left one hole open: the render half reads vertex, index and
texture memory after the guest resumes, and the guest has already seen the
segment's fences pass. A title that waits on a fence and then rewrites a
buffer (D3D's resource Lock does exactly that) can have its new bytes drawn.
The feature closes it.

## What Changes

- Toolkit (`src/kernel/nv2a_pb_scan.c`, `nv2a_pb_exec.c`): the spike's
  split, behind a config key, `det.pipe` (`RECOMP_DET_PIPE`, config tier,
  main table so the kernel reads it without the enhance layer). Opt-in and
  off by default. A netplay session does not turn it on (the user decides
  later). The handshake compares it as it will run, because a backend
  write-back into guest memory lands a grant later than in a stock walk.
- The hand-off moves to `src/kernel/nv2a_pipe_sync.c` (drain, barrier,
  position-aware gate), with no runtime dependency so it is tested on its own.
- The render race gets a guard, `det_pipe_guard` (debug key, default
  `copy`). While every guest thread is still parked, the visible half's
  tracker (`src/kernel/nv2a_pipe_track.c`) lists the guest bytes each draw
  reads: its vertex arrays over the draw's index range, and its enabled
  textures and palettes. The ack thread copies them into a shadow of guest
  memory at the same addresses. The render half reads a vertex array or a
  texture from the shadow when all of it was copied, else from guest memory.
  `fence` (hold the grant until the draws before the last fence are done),
  `all`, `off` and `verify` (copy, then count what the guest rewrote) stay as
  A/B arms. design.md D3 has the alternatives and their measured cost.
- Backend write-backs into guest memory (Metal `write_back` and
  `write_back_scaled`, D3D11 `blit_write_back`, `nv2a_pb_blit_guest`) land
  with every guest thread parked: in the barrier wait for a word before the
  barrier, else at the next drain. After one lands, the rest of that copy
  reads guest memory, not the shadow.
- `RECOMP_TRACE=pacing` (`xbox_PacingFlip`) reports from the visible half on
  the ack thread. The render half on the pipe thread used to call it, which
  raced the flip hold it reads, and its kick report measured the wrong
  thread's CPU time.
- `state_hash_every=n` (from the spike) hashes every nth pad poll. The lines
  it keeps are the ones a full run writes.
- Metal and D3D11 are mirrored. The CPU and GLES backends, the method survey,
  run-ahead checkpoints and runs without fixed results keep the stock walk
  (recorded in TASKS).
- Game (cat): `docs/env.md` rows (`RECOMP_DET_PIPE`, `det_pipe_guard`,
  `state_hash_every`) and the commented `[det] pipe` key in
  `packaging/config.default.toml`. No game code changes; any game on the
  toolkit gets the feature.

## Impact

- Stock runs: unchanged. The key is off, and outside the deterministic mode
  it does nothing even when on. The goldens of BLiNX 2, BLiNX 1, Breakdown
  and Shadow run with it off and on.
- Deterministic runs with the key on: guest RAM hashes equal the stock
  walk's (Mac Metal, Deck native, Deck Proton, native Windows D3D11). The
  speed-up is in design.md D9.
