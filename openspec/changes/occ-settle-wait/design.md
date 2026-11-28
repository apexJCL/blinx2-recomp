# Design: occ-settle-wait

## The wait op

```c
int (*wait)(void *ctx, void *q, uint64_t us);
```

Appended after `ctx` in `nv2a_occ_ops`, so ops tables written before it
(tests, a backend with no wait) are zero there and keep the polling loop.
It blocks until q's result is in on the GPU or `us` passes. 1 means the
work is done (a poll will take the result), 0 a timeout or "cannot wait".

`nv2a_occ_settle`, while the frame's budget lasts and a report is pending:

1. if there is a wait op and `spin` is off: `wait(pend[0]'s last query,
   budget left)`;
2. one flushing poll of everything pending and retired.

Reports are pending in push order and queries end in stream order, so when
the oldest is in the others mostly are too: one wake, one poll. A wait op
that returns at once (no fence) degrades to the old loop, one poll a turn.
The budget accounting (`frame_wait_us`, `settle_wait_us`) is unchanged.

## D3D11

Queries are handed out as `OccQ {ID3D11Query *q; uint64_t end;}`; `end` is
a running count of query ends. `occ_wait` signals the fence (`++fval`,
`ID3D11DeviceContext4::Signal`, then `Flush`) only when the last signal came
before q ended, so a settle signals and flushes once (the polls' GetData
did a flush each). It returns 1 when `GetCompletedValue() >= fval`; if
already so (the runtime's query tracking lags its fence, seen as a poll
that missed), it yields once with `SwitchToThread`. Else it reads
`GetCompletedValue` in a loop with `YieldProcessor` until the value passes
or the budget left ends. mingw's `d3d11_3.h` has
`D3D11_FENCE_FLAG_NONE` as 1 (Microsoft's is 0), so the flags are a literal
0, and the 11.4 IIDs are local constants.

### Why D3D11 does not block

The first version blocked: `SetEventOnCompletion` on an auto-reset event,
then `WaitForSingleObject` for the budget left. On the Deck at 2x
(enhanced), where the settle spends nearly the whole 8 ms budget every
frame, 5 runs of 6 had the rest of the frame about 9 ms slower than the
old loop: walk 40.7-41.6 ms against 32.0-32.5 ms, draw time 18.8-19.1 ms
against 13.8-14.1 ms, wall 41-42 ms (below 30 fps). The slowdown sat
outside the settle (its own time only rose from 7.8 to 8.2 ms), in every
150-flip bucket of the heavy section. A test exe that kept the fence's
signal and flush but spun on `GetCompletedValue` instead of sleeping ran
at the old loop's speed (walk 31.5-32.1 ms, 3 runs), so the blocking, not
the signal or the extra flush, is the cause. The likely mechanism is the
Deck's CPU clocking down while the walker sleeps 8 ms a frame (the APU
shares its power between CPU and GPU), which then slows the walker's
draws and DXVK's threads. At 1x, where the settle waits ~2 ms, blocking
was fine (walk 23.0 against 23.4 ms). Metal keeps the blocking wait: its
cost was `mach_absolute_time` and `__semwait_signal`, not a GPU API call,
and the BLiNX 2 Metal goldens keep their pace with it; a Metal walk A/B
was not run (open in tasks.md).

## Metal

`ensure_cmd` clears `s_cmd_occ_wake`; `occ_pass_begin` adds a completed
handler to `s_cmd` the first time a query takes a slot in it; the handler
broadcasts `s_occ_cv`. `occ_wait` commits q's buffer if it is still the
open one, then, under `s_occ_mu`, checks every buffer's status and sleeps
on the condition variable in slices of at most 1 ms
(`pthread_cond_timedwait_relative_np`), so a wake lost between the status
check and the sleep costs at most a slice.

## What the title sees

Same results at the same points: the wait ends when the results are in or
the budget is spent, as the loop did; only the CPU spent waiting differs.
The ctest runs one script four ways (spin, wait, no wait op, a wait op
that cannot wait) and checks the report words and the settle counters
agree, the late-result amend included, while the wait polls once a wake.

## Measuring

Deck D3D11 (the target), BLiNX 1 stage 1-3 pad replay, stock and enhanced,
display off, ABBA with two runs an arm, heavy window flips 1666-1891: wall,
walk, draw ms a flip, and `RECOMP_TRACE=d3d11_calls` GetData a flip. Arms:
base (toolkit e1f8d26), base with `occ_settle_us=0` (the frame-late bound),
the branch, and the branch with `occ_settle_spin`. Results are in tasks.md
and the summary.
