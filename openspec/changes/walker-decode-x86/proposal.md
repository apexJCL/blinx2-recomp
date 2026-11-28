# Walker decode on x86: what is worth building

## Why

Under Proton on the Linux/Proton host the walker's decode costs 3.9-4.4 ms a flip at the
stock clock, against about 0.7 ms on the Mac. The tracker item showed that half of
that is the clock: with the walker core pinned (`RECOMP_DEBUG=kick_nap=spin`)
decode falls to 2.2-2.4 ms. The tracker item part 2 proposed three structural
changes to cut the rest: a method dispatch table, a scan-once pass, and
range-based DRAW_ARRAYS. Each was costed from a symbolised profile of the
walker thread before building, and only the cheap, behaviour-neutral parts
were prototyped.

## What changes

- **Toolkit, `nv2a_pb_exec.c`:**
  - The three per-method bring-up traces (`pb_mlog`, `RECOMP_PB_EXEC_VERBOSE`,
    `RECOMP_SURF_TRACE`) are read once at init and gated by one flag; their
    bodies move to `exec_diag_prologue`. With none set (every player run),
    one branch skips them all on every method.
  - DRAW_ARRAYS fills its implicit indices with the count clamped once and
    the index count held in a local, not checked and stored per index.
- **Toolkit, `nv2a_pb_scan.c`:** the walk keeps the method header in
  progress (`left`, `subch`, `method`, `noninc`) and the exec and scan
  switches in locals, written back to the statics when the walk ends. As
  statics they were reloaded after every executor call.
- **Toolkit, `docs/reset-statics.md`:** the rows for the moved statics.
- **No behaviour change.** Same methods, same order, same output; the
  traces print exactly as before when set.

## Not in scope

- The full dispatch table (per-method function pointers) and the
  scan-once pass with batched execution: costed in `design.md`, not built.
- Range-based DRAW_ARRAYS (a draw record instead of index expansion):
  touches every backend's index path for under 2 % of walk.
