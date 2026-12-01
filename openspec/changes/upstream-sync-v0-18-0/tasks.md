# Tasks: upstream v0.18.0 sync

## 1. Toolkit merge
- [x] 1.1 `git merge --no-ff` of upstream v0.18.0 (37b61d58) on `merge/upstream-v0.18.0`, off
  posix-host/portability e27a20d1. Every conflict is resolved per hunk (no -X ours/theirs).
  The decisions are in design.md and notes/upstream-sync-v0.18/decisions.md. Merge commit
  01bcdfee.
- [x] 1.2 Semantic pass: the POSIX ctests found 13 semantic conflicts, each fixed in the
  merge (design.md, "Semantic conflicts"). The raw `GetEnvironmentVariableA` for
  RECOMP_PS_TEXT_CACHE now reads through recomp_env.
- [x] 1.3 Merged posix-host/portability 295dbc01 into the branch (d6ebc6c7), so it lands
  `--ff-only`.
- [x] 1.4 Runtime env page: a RECOMP_PS_TEXT_CACHE row (69158a28).
- [x] 1.5 Review rework (review of 0e64ff5a):
  - cc5c3898: mmio_decode.h takes upstream's x86-64 forms and is a superset of both
    decoders; a case per form in both decoder tests; SIB-without-base length fix.
  - a1d9d95f: kernel_irql_abi runs on POSIX with the DISPATCH gate on; kernel_io_apc keeps
    its refusal with the cause (4.3); apu_vp asserts the exact frame of the re-armed list.
  - db0a4c10 and its re-pin: +inf w at w 1 on the D3D11 and Metal epilogues too; the CPU
    comment corrected.
  - 40af7f15: test_flag_join_entry (entry JOIN_EFLAGS, back edge publishes ZF/CF, `_cf`
    from g_eflags); `lock ` stripped in `_flag_uses`; comments on the post-call g_eflags
    rule (`call $+5; pop` edge case) and `_lift_narrow_muldiv`. The BLiNX 2 gen
    regenerated on 40af7f15 is byte-identical.
- [x] 1.6 Re-review (review of 43d7e8e6):
  - The new mmio_decode cases ran natively on the PC (Windows 11, the vectored-exception
    decoder with FltSave.XmmRegisters, pinned llvm-mingw 20260922 x86-64, under the PC
    lock) on toolkit 5b4bb70f: ALL PASS (runs/upstream-sync-v0.18/mmio-win.out, script
    notes/upstream-sync-v0.18/bench/mmio-win.{sh,ps1}).
  - 5b4bb70f: help strings for RECOMP_APU_PACE_FRAMES (each 32-sample voice-processor
    frame, ~0.67 ms apart), RECOMP_APU_SSL_ADVANCE (through an empty segment list, no
    replay of a played list) and the wait trace (single-object waits that time out or
    last 500 ms or more), matching env.md; kernel_irql_abi_gate_off_test asserts the
    counted raising lower with the gate off; the mmio_ctx_xmm comment trimmed.

## 2. cat
- [x] 2.1 docs/env.md: config rows for RECOMP_APU_PACE_FRAMES, RECOMP_APU_SSL_ADVANCE,
  RECOMP_HEAP_SPLIT, RECOMP_PHYS_RAM_ALIAS, RECOMP_VIDEO_WIDESCREEN, RECOMP_VIDEO_480P and
  RECOMP_PS_TEXT_CACHE; the trace row `wait` (RECOMP_WAIT_LOG); `cs_mode=guest` on the
  RECOMP_CS_MODE row. Counts: Config 144, Trace 83 (scripts/test_env_doc.py).
- [x] 2.2 Regenerated gen (`blinx2 analyze`, `blinx2 recomp`, with the Ghidra export) on the
  merged lifter and disassembler, then built macos. Gen review in design.md: the same 11,811
  functions, 3.16M lines (main 3.35M), 7 unresolved stubs (main 19).

## 3. Gates
- [x] 3.1 Mac build OK. POSIX ctests (build/posix-ctest, run 3): 196 pass, 0 FAIL, 22 n/a or
  skip. pytest tools/recomp tools/disasm: 1173 pass, 5 skip. cat `uv run pytest scripts`:
  447 pass, 1 skip. ruff check and format are clean (notes/upstream-sync-v0.18/ctest-3.log,
  cat-pytest.log).
- [x] 3.2 Metal goldens, BLiNX 2 (attract, stage1, story) on the post tree, 3 rounds plus 2
  extra stage1 rounds. Attract 3/3, story 3/3 and stage1 4/5 pass. One stage1 run is
  INCOMPLETE: the anchor came early (flip 614 against 773), the known load flake, also seen
  on another tree today. Baseline: all pass (notes/upstream-sync-v0.18/bench/mac.md).
- [x] 3.3 BLiNX 1 on Metal. The game has no golden scenarios, so the gate is the tracker item
  title-to-stage pad replay (bench/b1-mac.sh), with gen regenerated on the merged toolkit
  (wt/upstream-v0.18/blinx: 9,627 functions, as on main). The run reaches the stage and quits
  at flip 2092 by pad_quit, rc 0, 0 faults, and the stage renders right
  (runs/upstream-sync-v0.18/b1/post). The main checkout's build is from 2026-10-27, too old
  to follow the script, so it is no reference.
- [x] 3.4 build-all with TOOLKIT=wt/upstream-v0.18/xboxrecomp (0e64ff5a), CLI=xboxrecomp-cli
  and WIN_BUILD_HOST=bench host-win. 4/4 pass: blinx2 f562a3d and blinx1 1b2fd37, each on
  macOS and on Windows built natively on the PC. Linux is skipped because the PC is on
  Windows (runs/upstream-sync-v0.18/build-all/results.tsv).
- [x] 3.5 D3D11 goldens with PC-built exes (post sha256 208b9680586e). Native Windows: 3/3
  rounds pass attract, stage1 and story, on post and baseline. Deck under GE-Proton11-7:
  all three pass on both. The first PC build of the merge failed to link upstream's
  d3d8_combiner_reuse test; fixed in 0e64ff5a (design.md, "Semantic conflicts").
- [x] 3.6 Speed against 295dbc01 + cat f562a3d9 (bench/mac.md, bench/d3d11.md).
  - Metal medians, post/base flips/s: attract 44.6/45.4, stage1 34.25/34.5, story
    52.9/54.0. The worst p99 frame ms is 1.13x.
  - PC D3D11, quiet round: 35.9/35.9, 33.6/33.6, 49.8/49.8.
  - Deck: 32.5/32.6, 31.1/31.3, 47.3/47.3.
  - No flips/s drop of 25% and no frame ms at 1.5x.

- [x] 3.7 Rework gates on toolkit 74487f93 (see 1.5): Mac build OK; POSIX ctests
  (build/posix-ctest, notes/upstream-sync-v0.18/ctest-4.log) 197 pass, 0 FAIL, 21 n/a or
  skips; pytest tools/recomp tools/disasm 1175 passed, 5 skipped; cat pytest 447 passed,
  ruff clean. Metal golden attract, stage1, story pass (runs/upstream-sync-v0.18/rework/
  logs/mac-golden.log). PC-built exe (run a2d78d6823ef), native D3D11 golden attract,
  stage1, story pass (rework/logs/pc-golden.log). No bench rerun: nothing moved.

## 4. Follow-ups (TASKS.md)
- [ ] 4.1 Flag plan, every_ret on BLiNX 2: one decoded jump table in sub_001CFFE0
  (0x1D01C8-0x1D01DB) gives `call far [eax+eax]` followed by `sbb`. That makes
  `_flag_boundaries` publish g_eflags at all 7,685 rets (13,440 sites; main 25). It is safe;
  it costs about 2% on Metal and nothing measurable on D3D11. Fix it upstream first.
  Reviewer's preferred fix: skip a `call far` with no target when the plan looks for live
  returned flags, and log when every_ret triggers. Skipping "bytes no edge reaches" is sound
  only if reachability is seeded from imm_code_refs and the switch targets.
- [ ] 4.2 The BLiNX 1 main pin (CLI v0.23.0) cannot read the `name:` hook slots in its
  game.toml. Builds need XBOXRECOMP_CLI_DIR until the pin moves (already known from the
  the tracker item build-all).
- [ ] 4.3 kernel_io_apc on POSIX: a K_FILE handle waits as always signalled in the shim
  (win32_compat.c `wait_single`), so an alertable wait on the file never runs a deferred
  APC (RECOMP_FILE_APC_DEFER). Check what a Windows file handle reports there, then match
  it on POSIX and drop the refusal.
- [ ] 4.4 mmio_decode_x64_posix (the Linux fault test) has the new forms but has not run;
  run it at the next Linux boot of the PC.
