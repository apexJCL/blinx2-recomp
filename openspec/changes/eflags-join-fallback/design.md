# Design

## The carried state

The new state is `("__join_eflags", [])`, plus its variant
`("__join_eflags_cf", [])`. `_make_condition` answers every jcc from it
with the popfd rules over `g_eflags`: CF bit 0, PF bit 2, ZF bit 6, SF bit
7, OF bit 11. The comment `/* join eflags */` marks these reads.

The `_cf` variant applies when the function tracks `_cf` and some edge
cannot be assigned: an unknown setter, or a switch or address-taken entry.
In that variant CF comes from `_cf`. Without this change a jb or jae there
read `_cf`, because the XCompress bit reader jumps into its refill. The
variant keeps that case exactly as it was, and CF then needs no publishing.

## Which blocks carry it

`_incoming_flag_state` is unchanged. A block carries the join state when
all of these hold:

- its merged state is None;
- it is not the function entry;
- it has predecessors, and every predecessor already has an out-state.

A block whose merged state exists but cannot answer one of its own
consumers (`__zf_from_dest` asked js) carries the join state too, since
each edge can answer that condition itself.

The pre-pass (fixed point) and the emit pass use the same rule. The entry
block and blocks with no predecessors keep `_flags` and are reported.

## What each block reads

`lift_basic_block` records on the lifter:

- the bits each consumer reads from the incoming state, before any setter
  in the block: jcc, setcc, cmovcc, fcmov, loope/loopne, lahf, sahf (OF),
  rep compares (ZF) and pushfd (all five);
- whether a consumer fell back while the incoming state still held.

## Need and publishing (after the emit pass)

- `need(B)` is what B reads. If B passes the join state through (its
  out-state is still the join state), `need(B)` also takes the `need` of
  every successor that carries the join state. This runs to a fixed point.
- For each carried block S and each predecessor P:
  - P's out is the join state: covered by P's own need.
  - P's out is the popfd `eflags` state: already in `g_eflags`.
  - P's out is a known setter: P publishes `need(S)` at its exit, as
    `g_eflags = (g_eflags & ~mask) | ...`. The bits P publishes to every
    successor are joined into one mask.
  - A bit P cannot answer, or that needs `_cf` in a function without it,
    stays unassigned and gets a reason.
  - P's out is None, P ends in an indirect jmp, or S is a switch or
    address-taken entry: the edge is unassigned and gets a reason.
- Publishing writes real flag values, so it never makes another reader
  wrong. A successor that does not read them pays one store.

## `_jf_*`

When `_edge_flag_plan` applies and the only carried read in the block is
its first consumer, the block keeps the `_jf_*` form, lifted as before. The
join state still flows to its successors through its out-state, so any
reads after it are published by the edges.

## Cost

- Only edges into carried blocks pay, and they pay one read-modify-write
  of the TLS `g_eflags` with the masked bits.
- Code without unknown joins is unchanged.
