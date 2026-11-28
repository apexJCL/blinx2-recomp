# Design

## Where the number comes from

`nv2a_occ_settle` already times its wait loop with the tracker's own clock
(`ops->now_us`) and adds the result to `frame_wait_us` and
`settle_wait_us`. One more add puts it in a global `nv2a_occ_wait_us` too.
The executor cannot see the backend's `struct nv2a_occ`, and the global
lets it measure without a new clock read. `reports_settle` reads the global
before and after `on_poll` and charges the difference, in ns, to
`s_perf.settle`.

The executor covers every settle a walk asks for, so the measurement sits
in shared code and both backends report it. Settles outside
`reports_settle` are not charged: the flip (inside `on_flip`, so in
`present`), the render-scale change (also inside `on_flip`) and the ack
thread's idle `nv2a_pb_poll` (outside the walk, nothing pending, no wait).
Charging them would take time out of decode that decode never held.

The settle runs on the ack thread, as the walker does, so a plain
`uint64_t` is enough. It has µs resolution, which is fine for a bucket
printed to 0.01 ms.

## Format

Each new field is appended to the end of its line. `prof_buckets.py`
matches `[PB-PERF]` with a prefix regex up to `kickwait`, the CLI's tests
check only the prefix, and the scripts read key/value pairs.
None of them breaks. `decode` keeps its name and position. Only its value
drops by the wait, which is the fix.

## Test

`tests/occ_reports` (`case_budget`) checks that the shared total moves by
exactly the tracker's `settle_wait_us` across the frame's settles.
`tools/prof/test_prof_buckets.py` checks that a line with and a line
without `settle` both parse.
