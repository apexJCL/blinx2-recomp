# Design: transform upload runs

## D1. Where the run is cut

The walk's parameter branch calls `nv2a_pb_exec_run(subch, method,
noninc, params, n)` when the executor runs (not the survey, which counts
every word) and at least two words of the header are left. `n` is bounded
the way the word-by-word walk would stop: at PUT when it lies ahead of the
word (`end_va > at`), at the contiguous window's end, and at the 4 MB word
limit. The call returns how many words it executed. The walk then moves
`va`, `words`, `s_method` and `s_left` by that much. If it returns 0, the
walk executes the current word with `nv2a_pb_exec_method` as before.

A walk whose PUT falls inside a header ends the run there. `s_left` and
`s_method` carry to the next walk exactly as they do word by word.

## D2. What the run takes

Only subchannel 0 methods in 0x0B00-0x0BFF: SET_TRANSFORM_PROGRAM
(0x0B00-0x0B7C) and SET_TRANSFORM_CONSTANT (0x0B80-0x0BFC). An
incrementing run stops where the method leaves its window (a header from
0x0B70 with 8 words gives 4 program words, then the walk asks again from
0x0B80 for the constants). A non-incrementing run keeps its one method for
all its words.

It refuses before `nv2a_pb_exec_method`'s first call (`s_exec_inited`),
so the one-time setup stays in one place. It also refuses while the
`pb_mlog` flip logs method by method, so the log stays complete.

## D3. Same state as word by word

Per word, `nv2a_pb_exec_method` does this for these methods:

1. `s_perf.methods++`;
2. `s_batch_pure = 0` when a batch is open (they are no draw method);
3. `merge_flush()` when batches are held (`merge_continues` is 0 for them);
4. `s_fence_ref_next = 0`;
5. the surface diagnostics, which skip them (surface methods only);
6. `vsh_method`: the `ff_ready` init, then the program or constant store.

Steps 2-4 are idempotent after the first word: `merge_flush` leaves no
batch held and restores `s_gpu.prim`, and the fence flag is already 0. The
run does them once, adds `n` to the method count, and then does step 6's
stores in a loop. That loop keeps the per-word rules: the slot bound
(`load < NV2A_VSH_SLOTS`, `cload < NV2A_VSH_CONSTANTS`), the pointer step
on component 3, `s_vsh_cgen++` per stored constant, and `prog_dwords` /
`const_dwords` per word.

The `pb_cost` trace charges a run to `D_EXEC` and to the run's first
method in the per-method table. That is diagnostic only.

## D4. `vsh_method` order

The program and constant windows move ahead of `nv2a_ff_method` and the
small switch. The windows are disjoint from every fixed-function range
(lights 0x1000-0x13FF, texgen 0x03C0-0x03FF, ...), so the answer for each
method is the same, and the `s_not_vsh` miss cache stays valid.

## D5. Statics

`inited` and `mlog_flip` move from `nv2a_pb_exec_method`'s locals to file
statics (`s_exec_inited`, `s_mlog_flip`), so the run can read them. The
rows in `docs/reset-statics.md` follow, with the same class and the same
reset rule.
