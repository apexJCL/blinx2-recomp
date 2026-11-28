# Tasks

- [x] Toolkit: `nv2a_vsh_slice_pos`, `nv2a_vsh_pos_prog`, the slice cache,
      callers in `nv2a_aspect.c` and both backends' `ao_sample`,
      `[PB-COST]` slice counters, `docs/reset-statics.md` rows
- [x] Ctests: slice fuzz (300k programs, oPos and ok bit for bit), the XDK
      case (slice length, constants, live and dead word changes, moved
      start, no FINAL), the no-oPos case
- [x] BLiNX 1: draw_distance help and env row name the frame cost
- [x] Gates: POSIX ctests 0 FAIL, Mac build, BLiNX 2 Metal goldens
      (attract, stage1, story CLOSE, exit 0), build-all with the toolkit
      worktree, cat and blinx pytest and ruff
- [x] Deck A/B: BLiNX 1 1-3 replay on Mac-built exes, enhanced ABBA (2 runs
      an arm) plus one stock run an arm, 0 of 1892 presents mismatched in
      every run. Heavy window (flips 1666-1891), enhanced: walk 32.97 to
      31.59 ms, draw 14.63 to 13.38 ms, 2.19 to 2.01 us a draw; wall stays
      at the 33.3 ms vsync, so the gain is headroom, not frame rate. Stock
      does not call the slice (one run an arm, within run noise)
