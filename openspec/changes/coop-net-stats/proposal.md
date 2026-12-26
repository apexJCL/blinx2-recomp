## Why

Online co-op (P1 `coop-p1-lockstep`) blocks a poll until
the partner's input arrives. A player who feels the game hitch has no way
to tell a slow link from a slow machine, or to see that a larger input
delay would help. The user asked (2026-12-24) for a connection
indicator in the stats strip's corner: under the stats when they are on,
alone in that corner when they are off.

## What Changes

- Toolkit `src/net/net_stats.{h,c}`: a pure function that turns
  `net_session_status` snapshots into one short line and a quality level
  (good, fair, poor, alert), and a small meter that measures the share of
  time the game waited on the partner over the last two seconds.
- `net_status` gains `quiet_ms`, the time since the partner's last
  datagram, and `wait_now_ms`, the poll in flight's wait so far (read
  under the session's lock with the other counters).
- The overlay's STATS layer draws the line: under the stats strip when
  `overlay.stats` is on, in its place when it is off, led by a dot in the
  theme's good, warn or bad colour. The kernel holds only a function
  pointer (`nv2a_overlay_set_net`), so it links no netplay code.
- `overlay.net_stats` (`RECOMP_OVERLAY_NET_STATS`), default on, and a
  "Connection strip" toggle on the Netplay page.

## Impact

- Shows only while a netplay session has started; a run without
  `RECOMP_NET`/`net.mode` never sets the line, so stock runs and goldens
  draw exactly as before.
- Render side only: the line reads counters, never guest RAM, the input
  rings or the hash; it changes no frame either peer computes.
- Every presenter that draws the overlay draws it (Metal, D3D11, GLES,
  the SDL path); the CPU rasteriser only builds.
