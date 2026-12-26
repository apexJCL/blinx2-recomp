## Why

Online co-op uses input lockstep: each peer runs its own
copy of the game and only pad states cross the network. P0
(`coop-p0-determinism`) showed that the deterministic mode
computes the same guest state on the Mac, the PC under Proton and native
Linux from one record, at real-time speed. P1 is the first
netcode: two players on one LAN, host and join by IP, each on their own
machine, in step.

## What Changes

- A toolkit net layer, `src/net/` (library `xbox_net`), game-agnostic and
  opt-in: UDP sockets (BSD and Winsock), a session (host, or join by IP),
  a handshake that checks the build, the game, the settings that feed the
  simulation and the mod set, and the host's saves handed to the joiner.
- The input exchange at the game tap (`usb_gamepad_game_press`) and on the
  USB report path (`usb_gamepad_report`), with a fixed input delay `D`
  (default 2 polls), a blocking poll, pacing with catch-up, and a
  "waiting" note.
- Desync detection: a hash of guest RAM spread over every 30 polls,
  exchanged; on a mismatch (or a guessed occlusion result) both peers
  freeze and write a local report with the inputs to replay it.
- Pause, disconnect (5 s note, 20 s end, the partner's port unplugged) and
  an audio fade while the guest waits.
- A Netplay page in the overlay menu; env rows; ctests with two peers over
  loopback.
- From the P0 handoff: integer division by zero defined the same on every
  host (lifter), an audit of GPU writes into guest RAM and of host libm
  calls that feed guest state, and the det profile set in code when a
  session starts (no DEBUG keys needed by a player).
- Mod API: a mod declares itself lockstep-safe; an enabled mod that does
  not is named and the session is refused.

Opt-in: nothing changes unless a session is asked for (`RECOMP_NET`, or
the Netplay page). The division change is the one stock change: x86-64
hosts now do what arm64 hosts already did (quotient 0) instead of crashing
on SIGFPE.

## Capabilities

- LAN co-op by IP for any game on the toolkit (BLiNX 2 first).
- The same session code serves P2 (codes, hole punching) and P3 (relay):
  only the transport's peer address and the packet seal change.

## Impact

- Toolkit: new `src/net/`; hooks in `src/usb/usb_gamepad.c`,
  `src/kernel/kernel_path.c` (session save dir), `kernel_guest_det.c`
  (catch-up pacing), `nv2a_backend_common.c` (occlusion guess counter),
  `src/apu/apu_gain.c` (fade); `src/enhance` (session start, Netplay page,
  mod flag, mod API v18); lifter division; ctests.
- cat: lockstep flags on its mods; `docs/env.md` rows; no BLiNX 2 netcode.
- Goldens: stock goldens must not move with netplay off. The division
  change regenerates gen (BLiNX 2 and BLiNX 1): gen diff and goldens.
