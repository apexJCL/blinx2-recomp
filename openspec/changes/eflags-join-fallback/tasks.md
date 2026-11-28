# Tasks

- [x] lifter: join eflags states in `_make_condition`, `publish_flags`
      (mask, `_cf` variant), pushfd, incoming reads recorded per block
- [x] translator: carried incoming rule (pre-pass and emit), `_jf_*` kept
      where it covers, need propagation, per-edge publish inserts
- [x] flag_fallbacks: class per site, `join_eflags` section,
      `live_unassigned`; `__main__` summary line
- [x] tests: unknown-edge join, inherited successor, merged state that
      cannot answer, the `_cf` variant, the report
- [x] gates: pytest tools/recomp tools/disasm, ruff, POSIX ctests
- [x] BLiNX 2 and BLiNX 1 regenerate: fallback counts before and after,
      gen diff stat, Mac builds, Metal goldens, flips/s A/B

## Results (toolkit abd389b0, 2026-11-27)

- BLiNX 2: `_flags` sites 198 -> 141 (every join reason gone: 42 all
  predecessors unknown, 13 some predecessor unknown, 1 join, 1 incoming
  cannot answer). 79 g_eflags joins, 32 fully assigned, 47 with an edge
  that has nothing to write (43 untracked instructions such as outsb, arpl,
  daa in data decoded as code at 0x32F000-0x331400; 6 imul edges, whose
  CF/ZF/SF the lifter does not model). live_unassigned 188, none in
  observed seeds. Game-code change: sub_000CE740's `js` at 0x000CEA9F (was
  never taken) now reads a per-edge `_jf`. gen diff: 3 files, +135 -107.
- BLiNX 1: 8 -> 7 unique sites (262 -> 261 emitted); sub_000D3D50's `jns`
  at 0x000DA083 (was never taken) now reads a per-edge `_jf`. Left: one
  join in a jump table decoded as code (0x001274A5, a dead branch), entry
  and unreached blocks, one adc setter gap. gen diff: 2 files, +7 -2.
- Gates: pytest tools/recomp tools/disasm 1112 passed; POSIX ctests 177
  pass, 0 FAIL; Mac builds of both games; BLiNX 2 Metal goldens pass
  (attract, stage1, story); flips/s and PB-PERF walk ms equal to the stock
  d5320d57 Metal runs of the same day. BLiNX 1 has no golden.json.

## Review rework (toolkit 6f4fccd6, 2026-11-27)

- [x] tests for the three hand-checked shapes (BLiNX 2 rejoin into `_jf`,
      back edge into a two-reader join, predecessor ending in a jcc)
- [x] a read after a call is published for and listed as an "after call"
      edge (class across-call): a callee may rewrite g_eflags
- [x] a merge whose later one-predecessor reader it cannot answer becomes
      a join (plan rounds, at most 4)
- [x] stc/clc/cmc after a join keep the join state (`JOIN_EFLAGS_CF`)
- [x] a predecessor with no line to write at is listed, not dropped
- [x] summary line: "_flags at joins"
- Results: BLiNX 2 gen byte-identical to abd389b0; flag_fallbacks
  by_reason, by_class, live_unassigned (188) and partial joins unchanged.
  pytest 1117 passed; POSIX ctests 177 pass, 0 FAIL.
