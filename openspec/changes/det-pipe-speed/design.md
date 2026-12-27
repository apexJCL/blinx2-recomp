## Context

det-pipe D9 measured the copy guard at 1-4% slower than the stock walk on
every host. All of its work is serial time inside the grant, with every
guest thread parked. On the Deck that was:
- the light walk: 2.9 ms a flip, about half of it the tracker;
- the merge: 1.9 ms, a sort of 40-90 thousand listed ranges a flip;
- the copy: about 1.1 ms for 10 MB.

A dirty-page count on the Mac (the `DETPIPE_DIRTYSTAT` experiment, not
kept) found:
- vertex arrays: 5-9 MB a flip, about 90% unchanged since their last copy;
- textures: 10-12 MB a flip, 100% unchanged.

All runs below are the det-pipe D9 replay (`coop2p-split.pad`, 8441 flips,
visibility fixed, guest RAM hashed at every pad poll). "Heavy section" means
flips 3000-7000, the split-screen gameplay.

## Decisions

### D1 The tracker lists spans, not draws

The executor merges a segment's consecutive draws over one array into a
batch and asks for the copy over the batch's whole index span. The tracker
used to add a range at every draw, and the hand-off sorted thousands of
ranges.

Each array's open span now remembers its slot in the list and the list's
epoch. The epoch bumps on a clear, and on a merge that reorders the list.
While the slot is valid and the span only grows, the range is widened in
place. Otherwise the span is listed anew, and the old range stays: earlier
draws still read it.

Fast paths:
- A draw inside the intersection of every enabled array's span returns at
  once (`cov_ok`). An array register write, or a new segment, drops that
  intersection.
- A draw with no texture register written since every stage was listed in
  the list's current epoch skips the stage loop (`tex_all_ok`).
- Bases and element sizes are resolved once per register change, not once
  per draw. The contiguous arena can grow, so they are also resolved again
  at each segment.

The result: about 700 ranges listed a flip (was 40-90 thousand), and a
merge of 0.05 ms on the Deck (was 1.9 ms).

### D2 The light walk takes runs whole

Most of a segment's words are runs the visible half has nothing to do with:
- the transform program and constant windows (0x0B00-0x0BFF);
- the index, draw-arrays and inline-vertex words (noninc 0x1800, 0x1808,
  0x1810, 0x1818).

For such a run:
- `nv2a_pb_scan` makes one light-executor call; its default branch only
  ends a fence pairing, which is the same for one word or many;
- the words go into the copy in one `memcpy`;
- the tracker reads them in one branch-free pass (`nv2a_pipe_track_run`).

The run is bounded exactly as the stock run is: PUT, the window's end, the
word limit, and 0x0C00 for an incrementing run.

Other words:
- They reach the tracker only when it reads that method
  (`nv2a_pipe_track_wants`); tests/pipe_track checks that the filter keeps
  every method the tracker reads.
- They call `pipe_light_method` directly. `nv2a_pb_exec_pipe_ok` has
  already run the executor's one-time setup.

### D3 The copy: one job list, split with a helper

Every range the hand-off copies is first committed into the shadow and
gathered into one list. The list is sorted and coalesced, because the
array, flip and segment lists can share bytes.

At 512 KB or more, the second half by bytes goes to a helper thread
(`nv2a-copy`, a lock and a condition variable). The ack thread copies the
first half and waits for the helper. One core's memcpy reached about a
third of the Deck's bandwidth. Below 512 KB, waking the helper costs more
than it saves. On the Deck this cut the copy from 2.6 to 2.2 ms a flip in
the heavy section.

Shutdown lets a job in flight end, then stops the helper. If the helper does
not end, shutdown leaves guest memory mapped, as it does for the pipe
thread. A copy posted after the stop runs on the ack thread.

### D4 Rejected: write detection, hashing, per-generation copies

The dirty count says a write-watch would cut the copy about 20 times. It is
still rejected, as in det-pipe D3:
- Guest memory has three views (RAM at 0, the contiguous window, the tiled
  view).
- Host code writes into guest memory (`read()` into a title's buffer)
  would fail with EFAULT, or ERROR_NOACCESS, instead of faulting.
- The guest's own `MmSetAddressProtect` and `NtProtectVirtualMemory` call
  VirtualProtect on the same pages.
- It needs a different mechanism on each host: no write-watch on macOS,
  soft-dirty on Linux clears the whole process, and GetWriteWatch only
  covers allocations made with MEM_WRITE_WATCH.

"Hash at the grant, copy only on change" reads half the bytes a copy
moves. But it needs a light-side record of what the shadow holds, kept
valid against every overlapping copy and write-back, and the backends hash
again anyway. On the Deck it was worth about 0.8 ms a flip at best. Not
done.

Copying an array once per buffer generation needs the same write
detection.

### D5 Write-backs go into the shadow

A gated backend write-back used to turn the copy off for the rest of the
segment (`s_shadow_off`). From then on, the alias check, a texture beside a
missed palette, and every later draw read live guest memory a grant after
the hand-off.

Now `nv2a_pb_pipe_guest_write(lo, pitch, row, rows)` names the rows the
backend writes. After the gate, with the guest parked, the shadow takes only
those bytes, before the render half reads again (`pipe_take_written`).
Later draws read the hand-off's bytes with the write-back over them, which
is what a stock walk's later draws read. A write-back that writes nothing
records no rows:
- Metal at 1 or 3 bytes a pixel;
- a 2D blit other than SRCCOPY, or other than BLEND_AND on 32-bit pixels.

`s_shadow_off` remains only for the case where the shadow cannot commit
memory.

`read_base2` with one of its two ranges held waits for the next grant, then
copies the missing range into the shadow beside the held one. It does not
do this when the missing range shares bytes with a listed range. The held
texture then still comes from the hand-off.

### D6 Stop, no pipe thread, the handshake

- A gate opened by a stop returns -1 (`nv2a_pipe_sync_gate`). Nothing is
  parked then, so the write is dropped.
- `s_pipe_mode` is atomic: shutdown clears it from another thread.
- No pipe thread (CreateThread failed): the render half runs on the ack
  thread at the next drain (`s_pipe_inline`), with the same reads and
  write-backs. Guest state then stays that of det.pipe, and the handshake
  stays true. With a barrier guard (`fence`, `all`) the render half runs
  whole in the grant. Those arms are A/B only and never in a session.
- The handshake sends `det.pipe=0` on the dxvk-native headless build, which
  demotes D3D11 to the CPU rasteriser before the first walk. Native Windows
  keeps D3D11 when headless.

### D7 Results

See tasks.md section 3 for the gates. Speed, flips/s over the whole replay,
same host and same session:

| host | stock | det.pipe `copy` | det.pipe `off` (no guard) |
|---|---|---|---|
| Mac Metal (M-series) | 41.9 | 44.3 (+6%) | 45.7 |
| Deck native (dxvk-native) | 23.0 | 25.5 (+11%) | 30.7 |
| Deck native, hash only at the end | 32.0 | 34.9 (+9%) | - |
| Deck Proton | 21.0 | 26.1 (+24%) | 28.2 |
| PC native Windows D3D11 | 32.2 | 33.9 (+5%) | 35.4 |

Before this change, `copy` was 1-4% below stock on every host (det-pipe D9).

Guest RAM hashes:
- `copy`, `off` and `verify` match stock on each host, every arm.
- The per-host hash values: Mac `ee739154`, Deck native `d9ee657d`, Deck
  Proton `20465ffa`, PC `a612d9d1`. They differ across hosts as in
  det-pipe D9, because the hosts run different settings (aspect, texture
  pack).

`verify` copies only and checks each copied range at the next grant. It
counts 115-125 ranges in 5 segments that the guest rewrote while they were
drawn. It reports 0 reads from guest memory and none that waited.

In the heavy section on the Deck (ms a flip):

| arm | light | copy | drain |
|---|---|---|---|
| det-pipe D9 `copy` | 2.9 | 3.0 (merge 1.9) | - |
| `copy` | 2.6 | 2.2 (merge 0.05) | 6.6 |
| `off` | 1.2 | 0 | 5.2 |

On the Deck, the clock decides most of it. In the heavy section, the stock
and `copy` arms run every core at 2.42 GHz and 5 W, while `off` runs at
3.46 GHz and 10 W. It is the same work: guest cycles per flip are equal
across the arms (perf). The menus run at 3.5 GHz in every arm.

The power limit is 15 W, so this is amd-pstate-epp's own choice
(`balance_performance`), not a power cap. Grant time, during which the
guest threads sleep, seems to tip it. That is a follow-up (TASKS), and the
det ring's park, not det.pipe, is the place to look.

The per-poll state hash costs the Deck about 12 ms a flip in every arm. A
session hashes far less often, so the `-nh` rows are closer to play.
