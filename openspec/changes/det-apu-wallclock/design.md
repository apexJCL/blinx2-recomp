## Context

In deterministic mode (det_pace=net in every co-op session) the guest
threads run one at a time on the det scheduler's token. The APU frame
thread renders one 32-sample frame per grant, 25 grants per vblank step,
back to back in `idle_step` while every guest thread is parked. Host-only
work (pacing, stats, logs) may read the wall clock. Nothing that guest RAM
or a guest-visible register depends on may read it.

## Decisions

### D1. The sequencer hold counts frames in deterministic mode

`mcpx_apu_frame_kind_det(d)` decides what `mcpx_apu_frame_kind(d, now_us)`
decides, but a sequencer that read off after rendering is held for
`APU_SEQ_HOLD_DET_FRAMES` = 2 x `XBOX_DET_APU_FRAMES_PER_VBLANK` (50)
granted frames. `seq_off_frames` counts them and restarts at each stop.

- Why 50. All of a step's frames run with the guest parked, so the title
  can write SECTL again only between steps. Fewer than 25 frames could
  run out inside the step in which the stop was seen. Two steps always
  reach the next guest turn, wherever in a step the stop fell.
- Stock mode keeps the 5 ms wall-clock window from eb7b1f58 unchanged.

### D2. The VP voice-lock hold gives up at once in deterministic mode

`vp_hold_locked_voices` waits up to `VP_HOLD_MAX_US` (2 ms of wall clock)
for the title to unlock a voice that is queued for the frame. In
deterministic mode the frame runs with every guest thread parked, so no
unlock can come: the wait always ran to the bound and then exempted the
voice. It now does that at once, without the wall time.

This was not a desync on its own (the outcome was the same every time),
but it was 2 ms of wall clock per held voice on every peer, and it relied
on the guest being parked.

### D3. Probe counters stay

`mcpx_apu_det_seq_counts` (held frames, holds that ran out) goes in the
`[NETPACE]` summary on each peer. Equal counts across peers are the check
for D1. They are run totals (reset-statics: keep).

### D4. Inventory of wall-clock reads reachable in deterministic mode

APU (`src/apu/`, toolkit be3f8745 line numbers):

| Site | Clock | Det mode | Guest-visible? |
|---|---|---|---|
| apu_core.c 1655 `mcpx_apu_frame_kind` | REALTIME | read on every frame | **yes**: held vs lightweight changes ep_frame_div and seq_ran. Fixed (D1) |
| apu_vp.c 2165-2203 `vp_hold_locked_voices` | REALTIME | read whenever a queued voice is locked | the outcome was the same (always timed out with the guest parked), only the wall time differed. Fixed (D2) |
| apu_core.c 321 IRQ trace | VIRTUAL | trace only | no |
| apu_core.c 840/892 `hs_trap`/`hs_submit` | REALTIME | host stats (audio_host trace) | no |
| apu_core.c 1362-1376 `throttle` | REALTIME | not called in det mode | no |
| apu_core.c 1390 utilization | REALTIME | 1 s debug stats | no |
| apu_core.c 1638-1651 gap check | REALTIME | warnings only | no |
| apu_core.c 1686 lockstat | QPC | lockstat trace | no |
| apu_core.c end-of-loop waits | REALTIME | `!det` only | no |
| apu_vp.c 1322 | REALTIME | a log line | no |
| apu_mmio_hook.c 158-304 | QPC / CLOCK_MONOTONIC | trace and fault bench timing | no |

Elsewhere, reachable in det mode:

| Site | Det mode | Guest-visible? |
|---|---|---|
| usb_gamepad.c `pad_ms` | the virtual clock when guest time is virtual | no |
| ohci.c 785/900/1128 GetTickCount | control-transfer latency and 5 s stats | no |
| pad_session.c GetTickCount | the pad recording's own times | no |
| nv2a_pb_exec.c `flip_now_ns` | the virtual clock in det mode | no |
| nv2a_kick_wake.c | how long the walker spins before it sleeps | no (host pacing) |
| xbox_memory_layout.c GR notify waits (`GR_NOTIFY_STALL_NS`, `GR_WATCH_NS`) | wall-clock bounds on the GPU notify handshake | **unproven**: when a bound runs out, the order of notify vs walk can change. Follow-up: audit under det (they apply with run-ahead or callbacks on) |

### D5. A desync leaves both games frozen with no way out

`enhance_net.c` handles `NET_POLL_FROZEN` with `freeze_forever()`: the
port-0 poll sleeps for good. It holds the det token, so the scheduler
logs "the token has not come back" every 10 s. The window stays up with
a toast, and the player has to close it.

- On the Deck in Game Mode, or fullscreen anywhere, closing it is not
  obvious.
- Scripted runs hang until killed. det-probe-1 sat frozen on both
  machines.

Decision (approved by the orchestrator 2026-12-25, implemented in this change, toolkit 3babf9d4):

1. A desync takes the path a partner who left takes (`NET_POLL_ALONE`):
   - the session ends;
   - this peer keeps playing alone with its own state, which is
     consistent on its own;
   - the session's saves are not copied (as now);
   - the toast says what happened and where the report is.
2. The in-game menu (on by default) gets a "Netplay: out of step"
   notice with two choices: keep playing alone, or quit.
3. For harnesses, `net_desync_exit` (DEBUG) exits the process with
   code 3 once the report is written.

A session started from the launch page keeps its existing path: back to
normal play 20 s after the desync, and no longer frozen while it waits.

## Risks

- A title that stops the sequencer for longer than two vblanks and
  expects lightweight frames sooner: same as stock, where the wall clock
  gave about 5 ms (fewer than two vblank steps).
