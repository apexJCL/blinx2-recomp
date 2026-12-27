## Why

`det.pipe` (det-pipe) runs the render half of each pushbuffer
segment on a pipe thread while the guest runs on. Its copy guard keeps the
render half from reading memory the guest rewrote, but it made det.pipe
1-4% slower than the stock walk on every host. The guard's work was serial
time inside the grant, with every guest thread parked: on the Deck, about
3 ms a flip of tracking in the light walk, 2 ms of sorting and merging the
listed ranges, and 3 ms of copying.

The tracker item is the speed round: make the guard cheap enough that det.pipe beats
stock on the Deck, native and under Proton, and close the review nits left
from the tracker item.

## What Changes

- Toolkit `src/kernel/nv2a_pipe_track.c`:
  - A growing vertex array span is widened in place instead of listed again
    at each draw. A segment now lists about 700 ranges a flip instead of
    40-90 thousand, and the merge at the hand-off falls from 1.9 ms to
    0.05 ms a flip on the Deck.
  - A draw inside every array's span, and a draw with no texture register
    written since the last listing, return at once.
  - Each array's base and element size are resolved once per register
    change, not once per draw.
- Toolkit `src/kernel/nv2a_pb_scan.c`:
  - The light walk takes runs of index words and transform-program words in
    one step (`nv2a_pipe_track_run`). It asks the tracker only for the
    methods it reads, and calls the light executor directly.
  - The copy goes through a job list. When a hand-off copies 512 KB or more,
    half of it by bytes goes to a helper thread (`nv2a-copy`).
- Review nits from the tracker item:
  - The alias check, `read_base2` with a held texture and a missed palette,
    and the reads after a gated write-back now read a shadow that holds the
    write-back's bytes. They no longer read live guest memory after the
    guest resumed.
  - A gate opened by a stop returns -1. The write is then dropped.
  - `s_pipe_mode` is atomic.
  - If no pipe thread can be made, the render half runs on the ack thread
    at the next drain.
  - The handshake sends `det.pipe=0` when the walk will not split: on the
    dxvk-native headless build, which falls back to the CPU backend.
- `det_pipe_guard=copy` stays the default. Write detection by page
  protection was measured as the bigger win but rejected again (design D4).

## Impact

- Stock runs: unchanged. The key is off by default, and outside the
  deterministic mode it does nothing.
- Deterministic runs with the key on: guest RAM hashes equal the stock walk
  on Mac Metal, Deck native, Deck Proton and native Windows D3D11. The
  speed-up is in design.md D6.
