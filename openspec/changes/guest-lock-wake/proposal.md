## Why

Auto Modellista (AM) runs its intro at 16-25 flips/s on the Moto Edge 20 Lite, and the movie plays at 1-4.5 fps with audio stutter. With `RECOMP_GUEST_LOCK=0` it runs at 60 flips/s with a 30 fps movie (profile in `notes/am-profile/README.md`, `runs/am-profile/`). AM needs the lock: without it, it hung on the Mac.

The cause is the guest CPU lock's wake-up, not the work. Four CRI ADX worker threads (guest priority 9 and 15) hand the guest CPU around about 14,000 times a second, through priority changes, suspend and resume, and handle lookups (ordinals 143, 231, 224, 246 and 250). Each hand-off, and each priority change or suspend (`sched_kick`), calls `WakeAllConditionVariable` on the one condition variable that every waiter sleeps on. Every waiter wakes, takes `s_lock`, sees that the CPU is not its own and sleeps again. On the A55 little cores, where the default `thread_place` puts guest workers, 70-80% of the workers' time is kernel time and 12-16% is futex. The real guest work is about 3% of the samples. guest-main waits 1-4 s at a time, and the 4 s hang guard (the valve) fires.

Moving the workers to the big cores (`thread_place=guest-worker:big`) gave 54-57 flips/s, but caused audio underruns: the workers then shared the two A76s with the APU frame thread, which uses 74% of one A76. Changing the quantum doesn't help.

## What Changes

- Toolkit `src/kernel/kernel_guest_cpu.c`: each waiter for the guest CPU sleeps on its own condition variable. A hand-off, a blocking release and a block wake only the waiter that can take the CPU: `sched_best()` with `guest_sched`, the head of the ticket queue without it. A priority change, suspend or resume wakes the best waiter only when the CPU is free and that waiter may take it now; otherwise it sets the preempt request as before and wakes nobody. The other waiters' preempt requests, which they raised when every hand-off woke them, are raised for them by the thread that takes the CPU. The order, the quantum, the 2 ms soft window and the valve are unchanged.
- Toolkit `src/kernel/kernel_bridge.c` (`thread_place`, the choice in `src/platform/thread_place.h` with a ctest, `tests/thread_place`): a `bigN` target (the n-th big core; the role stays unplaced on a host with fewer). On Android with the guest CPU lock on, the default places the guest threads and the APU frame thread on the big cores (D4 gives the measured choice). Without the lock, the Android default stays `guest-worker:little`. Desktop hosts place nothing, as before.
- Toolkit `src/apu/apu_core.c`: the APU frame thread logs its own role, `apu-frame`, so `thread_place` can place it and, on Linux and Android, it has its own OS name (today it inherits `guest-main`). On Windows it keeps `mcpx.apu_thread`, the name the `audio` spec gives it there.
- A new ctest, `tests/guest_lock_wake`, hammers the wake paths with both queues, also under ThreadSanitizer (`guest_lock_wake_tsan` in `tests/posix_ctest.sh`).
- Docs: the `thread_place` and `guest_sched` rows in `recomp_env.h` and `docs/env.md`; the new statics in the toolkit's `docs/reset-statics.md`; the `kernel-threads` spec.

## Capabilities

### Modified Capabilities
- `kernel-threads`: "Guest priorities order the guest CPU" says that a hand-off wakes only the waiter that takes the CPU, in both queues, and that a priority change that changes nobody's turn wakes nobody. A new requirement, "Host placement of the guest threads on phones", covers D4 and D5.

## Impact

- Every game with the lock on: BLiNX 2 (FIFO), AM and the other ADX titles with `guest_sched`. It changes what the game executes, so it takes the Metal and native Windows D3D11 goldens for BLiNX 2, AM on the Mac (no hang, intro and title), a Deck smoke and the phone measurement.
- Android placement changes only games with the lock on. BLiNX 1 (no lock) keeps `guest-worker:little`.
- The 2 ms soft window is measured after the change and changed only if the numbers call for it (tasks 4).
