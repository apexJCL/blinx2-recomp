## Why

Online co-op uses input lockstep: each peer runs its own
copy of the game and only pad states cross the network. That works only
if two machines given the same pads compute the same guest state, at the
game's own speed. The online co-op spike (`blinx2-online-coop`, design D2)
made that the P0 gate. Today neither half holds:

- the deterministic mode (`RECOMP_DEBUG=deterministic`) ran at 7.3 flips
  per wall second on the Mac (2026-11-03, before the walker rebuild),
  against the game's 30;
- the Mac and the PC part at the first pad poll in the mode (det D16),
  for a cause nobody chased.

The user funded the full co-op track and requires cross-play: Mac arm64
(Metal), Windows x64 (D3D11) and Linux.

## What Changes

- Measure the mode's speed on the current tree on the Mac and the PC,
  find where the wall time goes and remove what blocks real time, or show
  precisely what does.
- Close the doors through which a host leaks into guest state, so one
  record replays to identical per-poll hashes on every host:
  - the SSE reciprocal approximations (`rcpss`, `rsqrtss`, packed forms),
    which use the host's hardware estimate on x86 and an exact divide on
    arm64;
  - the libm transcendentals behind `RECOMP_PORTABLE_MATH`: one vendored
    implementation for every host;
  - floating-point contraction in the generated code;
  - anything else the first-divergence hunt finds (host facts, thread
    order, I/O completions, GPU results the game reads).
- A cross-host replay check that records once and verifies each host's
  replay against it, as a future merge gate for runtime changes.

Every fix that changes stock behaviour is behind the determinism switch
(`RECOMP_DEBUG=deterministic`) or a compile-time option that defaults
off; a fix that is free and stock-neutral may be unconditional, with the
stock goldens as proof.

## Capabilities

- Deterministic mode at real-time pace (P0a).
- Cross-host identical replay (P0b).
- A cross-host replay check (the spike's risk 4).

## Impact

- Toolkit: `templates/runtime/recomp_types.h` (SSE estimates, math hook),
  a portable math source, `src/kernel/kernel_guest_det.c` and the walker
  path in the mode, ctests.
- cat: CMake for the generated code's float flags if needed, the replay
  check scripts, `docs/env.md` rows for any new key.
- Goldens: Metal and D3D11 stock goldens for anything that reaches stock
  paths.
