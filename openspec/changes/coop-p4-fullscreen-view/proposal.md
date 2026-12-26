## Why

Online co-op runs the game's own two-player mode on each
peer, so each player sees the split screen: half the window for their own
cat, half for their partner's, though the partner has a screen of their
own. The user (2026-12-24): "couldn't we allow each player their own
full-screen view?" That is P4 of the epic's plan
(`blinx2-online-coop` D7): render-only, with the game logic and the lockstep
untouched.

## What Changes

- A toolkit feature, game-agnostic and opt-in: while a netplay session runs
  and `net.own_view` is on, the window shows only the local player's view,
  full screen, drawn at the window's resolution (not a stretched half).
- The guest frame is not touched. The backends give each frame-sized render
  target a second band of the same size (the texture is twice as tall),
  draw every batch of the local player's view a second time into that band
  through a remap, and present the band. Every stock path (occlusion tests,
  read-backs, frame copies, write-backs) keeps reading the stock band, so
  guest state is the same whether the feature is on or off.
- The split layout (two halves or four quarters) is found per flip from the
  surface clips the frame target was drawn with; views are ordered by rows,
  then columns, and the local view is the session's port (host P1, joiner
  P2).
- Remap: the scene and large 2D batches are scaled by the frame height over
  the view height about the view's centre (vertical field of view kept,
  sides cropped); HUD elements are moved to the window's top, centre or
  bottom band and keep their size.
- Metal and D3D11; the GLES backend announces the gap; the CPU rasteriser
  has no band.
- Netplay page row "Own full-screen view", key `net.own_view`
  (`RECOMP_NET_OWN_VIEW`), default off, per peer (not in the handshake).
  Debug key `own_view=<index>` forces a view without a session, for tests.

## Capabilities

- Each online player sees their own cat full screen, at their own window's
  aspect (Hor+ up to 21:9 with the game's 8:3 split views).
- Any toolkit game whose split screen uses surface-clip halves or quarters
  gets the same without game code.
- The band is the place the tracker item (each player's own render scale and
  tweaks) can later draw at its own scale.

## Impact

- Toolkit: `src/kernel/nv2a_view.{c,h}` (layout census, local view, remap
  math), both GPU backends (tall frame targets and depth, the duplicate
  draw, the band clear, present and host dump from the band),
  `src/enhance/enhance_net.c` (local view on session start and end), the
  Netplay page, the env table; ctest `nv2a_view`.
- cat: this spec, `docs/env.md` rows. No game code and no mod.
- Goldens: stock goldens do not move (feature off, and the session is off
  in goldens). The view code is idle unless a session with the key runs or
  the debug key is set.
- Cost while on: the local view's batches are drawn twice and frame targets
  take twice the memory.
