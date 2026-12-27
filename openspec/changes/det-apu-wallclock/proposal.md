## Why

The coop-audio review (notes/coop-audio/review.md) found a
determinism leak in the APU. In deterministic mode the frame thread decides
between a held frame and a lightweight one with a wall-clock window:
`mcpx_apu_frame_kind` gets `qemu_clock_get_us(QEMU_CLOCK_REALTIME)`, and a
sequencer that read off after rendering is held for `APU_SEQ_HOLD_US`
(5 ms, toolkit eb7b1f58). The two kinds leave different guest-visible
state:

- a lightweight frame advances `ep_frame_div` and clears `seq_ran`;
- a held frame does neither;
- those set the EP DSP's phase and the VP's and DSP's write offsets.

The wall time between two grants differs between the peers of a session
(and between runs of a replay), so the same frame can be held on one peer
and lightweight on the other: a desync.

## What Changes

- A probe: det-only counters of held frames and of holds that ran out,
  in the `[NETPACE]` summary, so two peers can be compared.
- In deterministic mode the hold counts granted frames: two vblank steps'
  worth (50), which always reaches the guest's next chance to restart the
  sequencer. Outside it nothing changes.
- The VP's voice-lock wait (`VP_HOLD_MAX_US`) gives up at once in
  deterministic mode, with the same outcome it always reached there.
- An inventory of the other wall-clock reads deterministic mode reaches.

## Impact

Toolkit `src/apu/apu_core.c`, `apu_state.h`, `apu_vp.c`, `apu.h`,
`src/enhance/enhance_net.c`; ctest `apu_monitor`. Stock (non-det) play is
unchanged.
