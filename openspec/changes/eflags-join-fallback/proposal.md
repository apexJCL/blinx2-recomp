# Assign the flags at joins instead of reading an unset `_flags`

## Why

The lifter keeps the arithmetic flags lazy. A jcc rebuilds its condition
from the instruction that set the flags. When it cannot say which
instruction that was, the jcc reads `_flags` instead. Nothing assigns
`_flags`: it is declared `int _flags = 0`. So that jcc is never taken, and a
setcc there writes 0.

Most of these reads sit at joins. One predecessor has a known setter, and
another has none or one that does not merge. Upstream v0.13.1's per-edge
`_jf_*` variables fix one shape of this: every edge is known, and only the
first consumer of the join reads the flags. The other shapes still read
`_flags`. They are joins with an edge whose setter is unknown, a merged
state that cannot answer the condition, and later consumers or successor
blocks that inherit the join's flags. On BLiNX 2 that is 198 sites
(`flag_fallbacks.json`). 62 of them are at joins or have unknown
predecessors, and 4 are merges that cannot answer.

## What changes

- **Toolkit (`tools/recomp`)**
  - A join whose incoming state is unknown now carries a "join eflags"
    state. Its consumers read the real flag bits from `g_eflags`, the
    per-thread EFLAGS image that popfd already loads.
  - Every edge into such a join, or into a block that inherits its flags,
    writes the bits those blocks read into `g_eflags`. Each edge takes the
    bits from its own last known setter, at the same point where the
    `_jf_*` sets go (`publish_flags` with a mask).
  - The `_jf_*` path stays where it covers every read. It still costs one
    local per edge.
  - An edge with no setter to take the bits from is listed in the report
    with its reason. The reasons are:
    - function entry;
    - flags left undefined by mul or div;
    - an untracked instruction (data decoded as code);
    - a switch or address-taken entry.
- **Report (`flag_fallbacks.py`).** The report keeps its `_flags` sites and
  adds a class to each one. It adds a `join_eflags` section: the joins it
  carried, how many are fully assigned, and the partial ones with their
  unassigned edges. A new `live_unassigned` count gives the reads that can
  still see a value no edge wrote.
- **Game repos.** They regenerate `gen/` only. No game code changes.

## Out of scope

- In-block setter gaps: adc or sbb asked for PF/OF, and stc asked for jl.
  These are separate rules in `_make_condition`, and the report lists them.
- Alias bodies that start at a jcc. Their flags come from another function.
