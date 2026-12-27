## Why

A netplay session refuses at the handshake when a mod that is on lacks
`XBOX_MOD_LOCKSTEP_SAFE` ("turn off the camera.free mod for netplay").
After the Netplay page's Host or Join relaunches the game, the player is
then back in a game that plays alone. To fix it they must turn the mod off
in normal play, relaunch, and turn it back on after the session. The user
hit this during the Mac and Deck hands-on (2026-12-25) and asked
that mods that do not support net co-op be off by default when the game
reloads into network mode.

## What Changes

- Toolkit mod layer (`src/enhance/mod.c`): a run that asks for a session
  (the relaunch's `RECOMP_NET`, or `net.mode` for scripts) holds every mod
  off that has neither `XBOX_MOD_LOCKSTEP_SAFE` nor `XBOX_MOD_HIDDEN`, for
  that process only, before its init. The mod never runs, its Mods page
  switch and settings are locked with the reason, and no config key is
  written. The relaunch back into normal play runs the mods as the config
  has them.
- `enhance_net_asked()`: the session question without side effects,
  asked by `xbox_mod_init` before `enhance_net_configure` runs.
- The player is told: a `[NET] switched off for the session: <mods>` log
  line and a toast at the session's start that names the mods whose
  switch was on.
- The handshake sends those mods as `~mod.<id>=off for the session`
  lines, which it does not compare, so their switch and settings can no
  longer refuse a session. The handshake still compares everything else,
  including the settings of the lockstep-safe mods that run.

## Impact

- Only runs that ask for a session change. A run without `RECOMP_NET` or
  `net.mode` takes none of the new paths, so stock runs and goldens are
  unchanged.
- BLiNX 2: `camera.free`, `crystals`, `entities`, `shop`, `stage_edit`
  and `debug_menu` are held off in a session. `glow`, `lod`, `lod_far`,
  `hud`, `walls`, `collision`, `fdm` and `speed` run as configured. The
  game code is unchanged: the mods keep their flags (design D5).
- Shared layer: every game with mods gets the rule from its existing flags.
