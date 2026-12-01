# Upstream v0.18.0 sync

## Why
The toolkit fork (`posix-host/portability`, e27a20d1) last merged upstream at v0.16.0
(f0f8a461). Upstream sp00nznet/xboxrecomp has since released v0.18.0 (37b61d58,
204 commits, 116 without merges). Some of them fix problems the fork had already fixed
(case-folded paths, the handle table, the x86-64 MMIO decoder, the voice mask, the POSIX
raster pool, the transform-constant fast path). Others are new to the fork:
- the lifter's call/ret/tail-jump flag publishing (fdebc22b, 00e95184), x87 control ops
  and MMX;
- disassembler fixes (f820d2f3, 0921bdea, 162d64c4, d4cbaaf2, 486b8005, 641032cf) and
  its CFG decode cache;
- heap block splitting, RAM-alias physical names and 64 KB VA alignment;
- the APU's frame pacing, the SSL advance switch and the idle-trap round robin;
- `FILE_NON_DIRECTORY_FILE`, the fd limit and the delete and wait logs.

## What changes
- Toolkit branch `merge/upstream-v0.18.0`: a real merge commit, not a squash or a
  rebase, so public `blinx2/portability` stays fast-forward and later syncs keep the
  ancestry. Then `posix-host/portability` (295dbc01) is merged in, so the branch lands
  `--ff-only`.
- Policy: upstream first on duplicates. Where both sides fixed the same problem,
  upstream's fix wins unless ours is shown better or a game needs it. Fork-only features
  survive: the Metal and D3D11 executor, recomp_env, enhancements, the g_eflags lifter
  with the joins, `_lift_narrow_muldiv`, and the lock xadd/cmpxchg flags.
  Every kept-ours case is listed with its reason in design.md.
- Upstream's raw `getenv` switches go through `recomp_env` rows, with upstream's
  defaults.
- cat branch `sync/upstream-v0.18`: gen is regenerated with `blinx2 analyze`, then
  `blinx2 recomp`, on the merged lifter and disassembler. docs/env.md gets a row for each
  key the merge adds, because the page lists every key the runtime reads.

Decisions and evidence are in design.md. Steps and gates are in tasks.md.

## Review
This is a merge record, not a feature, so there is no spec pass. The merge gets the
usual review.
