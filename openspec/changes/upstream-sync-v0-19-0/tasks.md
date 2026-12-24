# Tasks: upstream v0.19.0 sync

## 1. Toolkit merge
- [x] 1.1 `git merge --no-ff` of upstream v0.19.0 (e71693bb) on `sync/upstream-v0.19.0`, off
  posix-host/portability 624aa5c3. Every conflict resolved per hunk; decisions in design.md
  and notes/upstream-sync-v0.19/decisions.md.
- [x] 1.2 Semantic pass (POSIX ctests): one TryEnter definition, the guest_cpu helper, 10
  reset-statics rows, the combiner fast path reverted, shared-runtime guards and POSIX
  refusals for the new test dirs. RECOMP_MUTE and RECOMP_ETH_LINK through recomp_env.

## 2. Games
- [x] 2.1 docs/env.md: RECOMP_MUTE and RECOMP_ETH_LINK rows (Config 167), the
  RECOMP_CS_WATCH row updated.
- [x] 2.2 BLiNX 2, BLiNX 1 and Auto Modellista: gen regenerated (`analyze`, `recomp`) on the
  merged toolkit and, for the diff, on 624aa5c3. Review in design.md.

## 3. Gates
- [x] 3.1 Mac builds of all three games. POSIX ctests 230 pass, 0 FAIL (overlay's thread
  test failed once under load and passes 3/3 alone; it is untouched by the merge).
  pytest tools/recomp tools/disasm 1324 passed, 6 skipped. cat pytest 460 passed, ruff clean.
- [x] 3.2 BLiNX 2 Metal golden: attract, stage1, story pass (45.3 / 34.4 / 54.0 flips/s).
- [x] 3.3 BLiNX 2 D3D11 golden on the PC (PC-built exe): attract, stage1, story pass
  (34.5 / 33.6 / 49.8 flips/s; v0.18's quiet round 35.9 / 33.6 / 49.8).
- [x] 3.4 BLiNX 1 (no golden.json yet): the title-to-stage replay on Metal,
  post against a base built from the 624aa5c3 gen: both reach pad_quit at flip 2092, 0
  faults; the stage frames match (flip 1800 max 1, 1200 bad 0.05%); the early frames differ
  only by FMV timing. On the PC (D3D11, PC-built exe): pad_quit at flip 2092, exit 0, 0 faults.
- [x] 3.5 Auto Modellista boot-to-race smoke on the PC (am_race.pad, D3D11): in the race at
  lap 1/3 when the script ends (flip 13100), exit 0, no faults.
- [x] 3.6 build-all, TOOLKIT=the merge, CLI=xboxrecomp-cli, WIN_BUILD_HOST=bench host-win: 4/4 pass
  (blinx2 0fdeb12 and blinx1 9429d65 on macOS and natively on the PC; the stale-gen
  check did not trip); Linux skipped, the PC is on Windows (runs/build-all/20261223-204213).
- [x] 3.7 BLiNX 1 goldens (the tracker item's set, blinx 9429d65): attract and stage1 pass on Metal and
  on the PC (D3D11).
- [x] 3.8 Review fixes on the toolkit (kernel_cs_wakeup on POSIX, the rol/ror CF count, the CAS64
  alignment note): gen of all three games unchanged but for the header comment; quiet POSIX
  ctest 232 pass, 0 FAIL; pytest tools 1327 passed.
- [x] 3.9 Audio: BLiNX 2 attract WAV base vs post on the Mac matches within run-to-run noise
  (0.07 dB mean spectrum difference, same silences); XA2 underruns on the PC 0 for both. QRS front
  end music plays on the post toolkit (TryEnter); BLiNX 2 runs under RECOMP_CS_MODE=guest.

## 4. Follow-ups (TASKS.md)
- [ ] 4.1 SDL3 audio: keep the device paused until the queue holds the pacer's low mark
  (upstream 7b0dec4b on SDL2, Burnout 3 boot underruns).
- [ ] 4.2 Software-method trap method 1 (the XDK 3925 swap, upstream 4cecec69) in our
  nv2a_gr_notify mask, for a 3925 title that flips by trap.
- [ ] 4.3 Audit our FFP (nv2a_vsh_ff.c) against upstream's v0.19 rules: texture matrices,
  texgen, colour material, divide by w, partial position w.
- [ ] 4.4 CPU-backend check on the Mac after the merge (orchestrator): the CPU-rasteriser
  items upstream fixed on its executor (perspective colour, polygon offset, depth clamp,
  shadow compare, near-clip weight) are candidates there.
