## 1. Spec

- [x] 1.1 proposal, design, tasks

## 2. Toolkit

- [x] 2.1 Direct wakes only: per-slot and per-device condition variables; wake-all gone
- [x] 2.2 APU batch: `device_rounds(APU, 25)`, `DeviceDone` holds done until the last
- [x] 2.3 `det_affinity=auto|off|mask`, auto = `xbox_GuestDetCpuPick` or the `RECOMP_GUEST_CPUS` core; Linux and Windows only
- [x] 2.4 `det_spin` / `det_spinners`, Windows only, never with a one-CPU pin; atomic writes of the spun-on words
- [x] 2.5 `det_profile` hand-off latencies
- [x] 2.6 `recomp_env.h` rows, `docs/reset-statics.md` rows
- [x] 2.7 `guest_det`: APU batch, CPU pick, hammer (same turn log parked and spinning); `guest_det_tsan`

## 3. Cat

- [x] 3.1 `docs/env.md` rows (and the stale tier counts)

## 4. Gates

- [x] 4.1 Mac build, `tests/posix_ctest.sh build/posix-ctest` 0 FAIL (TSan included), reset_statics check
- [x] 4.2 Det RAM hashes = det.pipe baseline, det.pipe off and on: Mac Metal, Deck native, Deck Proton, PC D3D11
- [x] 4.3 Sessions Mac host <-> Deck joiner (native, Proton) in step
- [x] 4.4 fps table baseline vs new, replay and session, every host
- [x] 4.5 Goldens BLiNX 2 and BLiNX 1: Metal, Deck Proton, PC
- [x] 4.6 `notes/build-all.sh` with this toolkit
- [x] 4.7 Review, findings fixed, re-review

## 5. Native Deck joiner in sessions (spike open item)

- [x] 5.1 Profile a native joiner session with `det_profile` against the same replay: clock, ring time, where the extra ring time goes
- [x] 5.2 Threads a ring thread starts no longer inherit its CPU (D6); the clock gap is a follow-up
