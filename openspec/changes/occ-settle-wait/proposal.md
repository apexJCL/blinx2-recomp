# The occlusion settle waits on the GPU instead of polling

## Why

`nv2a_occ_settle` (toolkit, from occ-reports 7181ea4) makes
sure the title never reads a visibility test as incomplete: at the end of
each walk, before a semaphore release that follows a report, and at the
flip, it waits up to `occ_settle_us` a frame (8 ms) for the pending
results, then settles what is still out with the address's last count and
amends it when the late result lands.

The wait was a loop that polled every pending query. Profiles of BLiNX 1
stage 1-3 put a real cost on it:

- PC D3D11: about 1.7 ms a flip in the loop and most of the
  ~8.8k `ID3D11DeviceContext::GetData` calls a flip, each with a flush.
- Mac Metal: `mach_absolute_time` and `__semwait_signal` in the
  loop are about 38% of the nv2a-ack walker's samples.
- The Deck (DXVK): 19 of the heavy section's 28 reports a flip are still
  out after the budget, so the walker pays the whole wait most frames.

The loop waits on GPU latency, so stopping it early only adds polls. It
also takes CPU time from the threads that feed that GPU (DXVK's CS and
submit threads on the Deck's four cores).

## What changes

- **Toolkit, shared:** `nv2a_occ_ops` gains an optional `wait(q, us)`.
  The settle waits on the oldest pending report's last query and polls
  once when the wait returns, instead of polling every query in a loop. The budget, the results and
  the settle's outcome (exact, stale, beside, first, amend) are unchanged,
  so the title reads the same.
- **D3D11:** an `ID3D11Fence` (D3D 11.4, which DXVK has) is signalled once
  a settle, after the queries it covers, and the walker reads its value in
  a loop until it passes or the budget ends. It does not block on the
  fence's event: on the Deck that made the frame slower (design, "Why D3D11
  does not block"). Without 11.4 the backend says so once in the log and
  the settle polls.
- **Metal:** each command buffer that takes a visibility slot gets a
  completed handler that wakes the settle; the walker sleeps on a condition
  variable in 1 ms slices.
- **`RECOMP_DEBUG=occ_settle_spin`:** the polling loop, for an A/B with one
  exe. The occ totals line gains the settle's waits and polls.

## Not done

- Reading the previous frame's results (no wait at a walk's end): it trades
  a frame of latency where the title reads a test in the same frame (BLiNX
  2's LOAD GAME), and Burnout 3's sun glare needs the in-frame count where
  the GPU keeps up. `occ_settle_us=0` already gives that
  behaviour, so the A/B measures it as an arm, not a code path.
