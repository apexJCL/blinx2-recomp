## 1. Targeted wake (toolkit branch `guest/wake`)
- [x] 1.1 Per-waiter condition variable, `wake_next()` for every broadcast, both queues (D1)
- [x] 1.2 A wake only for a waiter that can take the CPU now; `sched_kick` through it (D2); waiters' preempt requests raised for them (D3); the releaser that must queue ends its soft window (D2)
- [x] 1.3 Counters and the `[PACING] guest wakes` line (D7); the waiter count atomic (fast checks read it off the lock)
- [x] 1.4 `tests/guest_lock_wake`: both queues, a priority change that changes no turn, and the hammer at the 2 ms and a 30 s poll; `guest_lock_wake_tsan` in `tests/posix_ctest.sh`
- [x] 1.5 Built and run on the Mac: `tests/guest_lock_wake` (also TSan, 10 in a row), `tests/guest_sched` and `tests/guest_cpu` 30 runs in a row. The TSan build first failed: `waiting_peek`'s compare-exchange stored, racing the plain reads under `s_lock` (now an atomic load, 24299a99), and TSan's thread-leak reports for the compat threads nothing joins aborted it on macOS (off in that test, c3a269f4)

## 2. Placement (toolkit)
- [x] 2.1 `apu-frame` role for the APU frame thread (D5)
- [x] 2.2 `thread_place` `bigN`; the Android lock-on default (D4); env rows (`recomp_env.h`, `docs/env.md`)
- [x] 2.3 Review fixes: `reset-statics.md` rows for the new statics (`reset_statics.py check` 0); `apu-frame` keeps `mcpx.apu_thread` on Windows (D5); `bigN` past the host's big cores leaves the role unplaced, in `thread_place.h` with `tests/thread_place` (D4); the FIFO fast path reads the clock only after a wake; the APK asset list split on CR too
- [x] 2.4 Built and run: `tests/thread_place` (in the posix ctests, 5.1)

## 3. Phone (Moto Edge 20 Lite, AM intro, runs/am-profile tools; data D:\bench\archive\guest-lock-wake/)
APKs built on the PC with gen regenerated: base toolkit 28079bfa (3974d01f + the tracker item), wake 547b00b7. Means over 30-110 s of 120 s runs; underruns are AAudio's count, starves the host's.
- [x] 3.1 Targeted wake with the old placement (`old`)
- [x] 3.2 Placement (a), (b, the default), `RECOMP_GUEST_CPUS=6` (`gc`), and (c) guest-main unplaced (`pc`)
- [x] 3.3 The table:

| run | flips by 120 s | flips/s | movie fps | longest guest wait | waits >= 1 s | starves | underruns |
|---|---|---|---|---|---|---|---|
| user APK, defaults (base.u) | 1200 | 19.1 | 0.4 | 4002 ms (valve) | 22 | 5 | 36 |
| base.1 | 900 | 18.7 | 0 | 2230 ms | 20 | 0 | 0 |
| base.2 | 4200 | 44.5 | 4.5 | 895 ms | 0 | 0 | 1 |
| wake, default (b) x3 | 6600-6900 | 52.9-56.1 | 29.8-29.9 | 206-282 ms | 0 | 0 | 3-5 |
| wake, old placement x2 | 6600-7200 | 55.8-59.9 | 18.8-20.8 | 323-375 ms | 0 | 0 | 1 |
| wake, (a) both A76s x2 | 6900 | 56.6-57.1 | 29.4-29.8 | 167-223 ms | 0 | 1-2 | 22-27 |
| wake, GUEST_CPUS=6 x2 | 6600 | 54.2-54.4 | 29.8-29.9 | 282-283 ms | 0 | 0 | 1-2 |
| wake, (c) guest-main free x2 | 6300-6600 | 55.5-56.0 | 29.6-29.8 | 4001-4004 ms (valve) | 4-10 | 0 | 1 |
| wake, (b) + pacing trace | 6000 | 52.8 | 29.8 | 4002 ms (valve) | 8 | 0 | 0 |
| user APK, RECOMP_GUEST_LOCK=0 | 7200 | 60.0 | 29.8 | - | - | 0 | 1 |

- [x] 3.4 Default (b): the movie at 30 fps (Deck parity) and no starves. (a) costs audio (22-27 underruns, starves) as tpbig did. The old placement keeps flips at 60 but the movie at 19-21 fps (the decode workers on the A55s). `GUEST_CPUS=6` is (b) by another key. (c) let the D7 gap fire the valve in both runs. The wake counters (pacing run): about 13,000 wakes a 10 s window with 0-2 in vain, and about 340,000 priority changes or suspends that woke nobody, each a broadcast before.

## 4. Soft window
- [x] 4.1 Soft admissions past 2 ms: 0-1 a 10 s window (ordinals 246 and 159). Time-critical breach lines: 1 in the four wake runs (NtSuspendThread, 231, ran 4.04 ms), against 22-24 a run on base. Not changed.
- [ ] 4.2 Follow-up: the D7 gap still fires the valve now and then (one run in six with (b), where a traced run had an ADX worker at 15, tid 1013, spinning 4 s with no kernel call at the movie start; both (c) runs). The valve rescues it; the model gap is the tracker item's.

## 5. Gates
- [x] 5.1 Mac build; `tests/posix_ctest.sh build/posix-ctest` 0 FAIL (222 pass); the new ctest under TSan; `reset_statics.py check` 0
- [x] 5.2 BLiNX 2 goldens on Metal and native Windows D3D11: attract, stage1 and story pass on both. Metal flips/s 45.4, 34.4, 54.0 against 45.6, 34.4, 54.1 on the base
- [x] 5.3 AM on the Mac (Metal): intro and title 300 s, two runs per arm, lock on: no hang, no valve, no wait of 1 s, 49 flips/s in all four (vblank-paced); process CPU 25% against 32% on the base. In 11 boot runs per arm the valve fired in one of each (wake: a level-10 holder looping on critical sections before the first present; base: an ADX worker at 15 spinning at a back edge); both recovered (4.2)
- [ ] 5.4 Deck smoke (native Linux): BLiNX 1 or AM
- [ ] 5.5 Spec delta `kernel-threads`
