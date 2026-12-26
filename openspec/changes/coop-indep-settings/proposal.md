## Why

Online co-op (`coop-p1-lockstep`) refuses a session unless
both players use the same render scale, aspect and HUD keys, because in
BLiNX 2 those settings still reach guest memory. The user wants each
player to tune the picture to their own screen and still play together
(2026-12-24). The spike (`notes/coop-indep/findings.md`, posted
on the tracker item) measured every setting with whole-RAM diffs of det replays:

- **render.scale** reaches guest state two ways:
  - the *Detail follows resolution* bundle (`src/lod_scale.c`) writes the
    LOD thresholds and the stored skeleton level from the scale, and the
    level drives the hand point that aims shots and the vacuum;
  - occlusion results: at a different resolution 80 of 14865 visibility
    results flip (a sliver of the sun past an edge), and the flares'
    logic reads them.
  With the bundle on the larger scale on both peers and every result
  fixed visible, a 1x host and a 3x joiner ran 21600 polls (720 hash
  windows) with 0 desyncs.
- **display.aspect** widens the main view's planes, which the logic's
  cull reads (stored levels, the off-screen counter), and widens the far
  sea fan in guest memory.
- **HUD keys** shift sprite vertices in a queue page (0x900000) only.
- **glow** scales a weight for one call and restores it: no guest change.

## What Changes

Three phases, each its own merge with the full gates:

- **A, per-player scale.** `render.scale` leaves the compared handshake
  keys and goes out as the informational `~render.scale`. Both peers take
  the larger of the two as the session's scale, which the detail bundle
  follows (`enhance_net_sim_scale()`). When the scales differ, every
  visibility result is fixed visible on both (`net_occ`), so flares show
  through walls until A2. The connect toast says so, and the wiki's
  Online co-op page explains it.
- **A2, the host's visibility on both.** The host sends its own
  visibility results, one record per GPU flip, with the INPUT packets
  (protocol v3). Both peers apply the host's results at a fixed lag of K
  flips, counted from `net_session_delay_floor()`, so flares hide behind
  walls again with mixed scales. A record that does not arrive in time is
  a desync event.
- **B, per-player aspect, HUD keys and glow.** In a session, the guest's
  main view keeps its stock planes. The widening moves to the draw path
  and the sea fan widens host-side. The HUD queue and the other
  render-only ranges are declared to the state hash. The aspect and the
  HUD keys leave the compared keys, after a long A/B proves the remaining
  differences stay inside the declared ranges.

Stock single player is unchanged: every new path runs only in a netplay
session. The debug keys `occ_log` and `occ_fixed` are DEBUG tier.

## Impact

- toolkit: `src/enhance/enhance_net.c`, new `src/enhance/net_occ.{c,h}`,
  `src/net/net_session.{c,h}` (info helpers; A2: the aux stream),
  `src/net/net_proto.{c,h}` (A2: protocol v3),
  `src/kernel/nv2a_backend_common.{c,h}` (A2: per-flip result hook),
  `recomp_env.h` rows, ctests `net_session`, `net_occ`.
- cat: `src/lod_scale.c` (the session's scale), `docs/env.md`; B: the
  aspect wrapper in `recomp_manual.c` and the HUD layer.
- wiki (held for the co-op release): the Online co-op page.
