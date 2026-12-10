# Launch page: the menu before the game (prelaunch-screen)

## Why

The Android app has no launcher and no config file a player can reach: the
first thing a phone player sees is the game, with the picture, the touch
controls and the sound as they come. The user (2026-12-04) asked for a
screen before the game with the common visual tweaks and a switch to turn
it off, either as an Android screen or as the overlay menu shown before
the game starts, the overlay route on the first launch only.

## What changes

- The toolkit's in-game menu opens before the guest starts, on a new
  **Start** section ("Before you play"): Start game, the settings players
  change first, grouped (Picture, On screen, Touch controls, Sound, Game),
  and "Show this screen at launch". Start game saves (the menu's own Save,
  `enhance_cfg_patch`) and closes; the boot goes on in the same process.
  The other sections stay in the rail, so the mods and every other setting
  are one step away; Stats, Debug and Recordings are hidden until the game
  runs.
- New key `prelaunch.show` (bool; env `RECOMP_PRELAUNCH`): default
  **true on Android, iOS and iPadOS** (the user, 2026-12-04), false everywhere else, so desktop stock behaviour is
  unchanged. It is also the first-launch marker: the page opens with its
  switch already off as an unsaved change, so Start game writes
  `prelaunch.show = false` and later launches go straight to the game. The
  Files section's "Launch page" row turns it back on.
- Rows follow what the run's backend draws, by a capability query
  (`pb_backend_caps`, `PB_CAP_*`), not a per-backend list in the page: a
  row the backend does not draw is left out of the page and named in one
  "Not on this renderer yet" row. The same query marks those rows read
  only on the regular sections under GLES. When GLES gains render scale and
  Hor+ (GLES task 7.1) its caps gain the bits and the rows appear.
- Debug `RECOMP_DEBUG=prelaunch_at=ms[,key=value...][,start|cancel]`
  drives the page for the Mac checks.

## Not in this change

- Windows (Win32 window) and the dxvk D3D11 swap chain: no page; the key
  says so in one line and the row is read only there (design D5).
- A mod's switch without `on_enable`, `display.aspect` and
  `present.surface` still apply at the next start (design D4).
