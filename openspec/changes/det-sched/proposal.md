## Why

The det-cost spike (`notes/det-cost/findings.md`) measured what
det mode still costs once det.pipe takes the render half off the ring.
Three host-side costs stood out, all invisible to the guest:

- Every hand-off of the det token woke every guest and device thread (one
  condition variable for all of them). That is ~390 passes a flip, each
  waking ~15 threads that went back to sleep: on the Mac, a fifth of the
  det frame.
- The APU's 25 frames per vblank step were 25 grants, each waited for by
  the stepper.
- The ring is serial (guest thread, timer, USB, APU, GPU ack, next guest
  thread) but hops across four cores, each about a quarter busy. A host
  that clocks by load keeps the clock low: the Steam Deck stayed at
  2.4 GHz instead of 3.4.

The prototypes gave, in flips/s on the det.pipe replay: Mac 43.3 -> 55.4,
Deck native 25.0 -> 30.0, Deck Proton 25.8 -> 28.1, PC 33.3 -> 40.2;
sessions with a Deck joiner 22.0 -> 26.5 (native) and 19.1 -> 27.6
(Proton). The RAM hashes stayed byte-identical on every host. The user
approved productizing them on 2026-12-27.

## What Changes

Toolkit `src/kernel/kernel_guest_det.c`, det mode only:

- **Direct wakes, the only mode.** One condition variable per ring slot,
  and one for each device's grant and one for its done. A hand-off wakes
  its target only. The wake-all condition variable is gone; an unwind or a
  device leaving still wakes every waiter.
- **The APU's step in one grant.** The stepper grants the APU thread the
  step's 25 frames at once; the thread runs them back to back and the
  stepper wakes once, after the last.
- **The ring on one CPU by default** on Linux and Windows hosts (Wine
  included): every guest thread at its join and every det device thread at
  its first wait go to one logical CPU, the lowest the process may use from
  cpu 2 up, or the `RECOMP_GUEST_CPUS` core when one is named. The det.pipe
  thread, its copy helper, audio and the GPU's threads stay unpinned.
  macOS has no thread affinity and Android may have a little core at cpu 2,
  so neither pins. New debug key `det_affinity=auto|off|mask`.
- **Spin before parking, Windows only, off by default.** New debug keys
  `det_spin=us` and `det_spinners=n`. Ignored when the ring is on one CPU.
- `det_profile`'s S line gains the hand-off latencies
  (`L pass_us grant_us done_us spun slept |`).
- `guest_det` ctest: the APU batch, the CPU pick, and a hammer whose turn
  log must be the same across runs, parked or spinning; it runs again
  under TSan (`guest_det_tsan` in `tests/posix_ctest.sh`).

Cat: the three keys' rows in `docs/env.md`.

Not in this change: the state hash, a pipelined DSP, clock relaxations, and
det.pipe's default (it stays opt-in).

## Impact

- Stock (non-det) runs: no change; every path here runs only in det mode.
- Det runs and sessions: guest state unchanged (host scheduling only), so
  no handshake key; both peers of a session still need the same build.
- Hosts: Linux and Windows det runs pin by default; `det_affinity=off`
  undoes it.
