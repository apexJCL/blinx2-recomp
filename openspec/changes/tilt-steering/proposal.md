## Why

Auto Modellista runs on Android and iOS with the on-screen touch controls
(openspec change touch-controls, archived 2026-12-03). Steering a car with
a thumb on a virtual stick is the weakest part of that setup: the stick has
no spring and no edge to feel, so holding a gentle line through a long
corner is hard. Racing games on phones solve this by letting the player
tilt the phone like a steering wheel. The user asked for the same
(2026-12-06).

User decisions (2026-12-06), binding on this change:

- **Optional and off by default.** Nothing changes until the player turns
  tilt on.
- **Opt-in per game.** Only a game that opts in shows the setting. Its
  config names the stick axis that tilt drives (Auto Modellista: left
  stick X).
- **Shared layer.** The feature lives in the toolkit and reaches every
  game with no per-game code; a game only configures it.

## What Changes

Toolkit (`posix-host/portability`), game-agnostic:

- **A tilt source in `src/input`.**
  - `tilt.c` is pure: no SDL, no clock. It holds the config, a
    complementary filter on the gravity vector (accelerometer, with the
    gyroscope when there is one), the steering angle (rotation about the
    screen normal), the calibration of the centre, the angle-to-axis
    maths and the last-input-wins arbiter.
  - `tilt_sdl.c` opens the device's accelerometer and gyroscope through
    SDL3's sensor API on Android and iOS only, feeds their samples and
    the display's orientation to `tilt.c`, and closes them when tilt is
    off. Every other host compiles a stub: no sensor subsystem is
    started, nothing is offered.
  - `input_core.c` passes port 0's mapped pad through the tilt filter
    after the probe, the touch source's way: a hook that is NULL while
    tilt is off, so a stock probe pays one pointer load.
- **Config keys `[tilt]`** (enhancements layer), each with a `recomp_env`
  row and a cat `docs/env.md` row:
  - `tilt.axis`: the game's opt-in, `left_x`, `left_y`, `right_x`,
    `right_y` or `none` (the default: not offered). Set in the game's
    `config.default.toml`.
  - `tilt.enabled` (default `false`), `tilt.range` (degrees of tilt for
    full lock, default 30), `tilt.dead_zone` (degrees, default 2),
    `tilt.smoothing` (0 to 1, default 0.5), `tilt.invert` (default
    `false`).
- **The menu.** A "Tilt steering" group on the Controls page, only where
  tilt is offered (the game opted in, a phone or a tablet, an
  accelerometer answered): the five settings live, plus a "Re-centre"
  action.
- **The touch layout.** A new control, `tilt_centre`, a small button that
  re-centres. Drawn only while tilt is on; a game's `[touch]` layout can
  place or hide it like any other control.
- **Mod API v15.** `api->tilt_recentre()`, so a game's mod can re-centre
  at a moment only the game knows (a race starting).

Auto Modellista (`automodellista/recomp`, branch `tilt/am` off
`android/am-fresh`):

- `packaging/config.default.toml`: `[tilt] axis = "left_x"` and the
  documented defaults (tilt stays off).
- A small hook-only mod, `tilt_mod.c`, that calls `tilt_recentre` when a
  race starts (`set_car_base_data`, the root `jp_handling` already
  hooks). Guarded by the API size: on an older toolkit it is left out.

No CLI change: the opt-in is a config key, and the CLI already stages the
game's `config.default.toml`.

## Impact

- Stock and the goldens: unchanged. Tilt is off by default, desktops never
  start SDL's sensor subsystem, and the input core's hook stays NULL.
- Hosts: Android and iOS only. A phone with an accelerometer and no
  gyroscope works with more smoothing lag.
- Other games: none until they set `tilt.axis`.
- Tests: a new ctest, `tests/input_tilt`, feeds fake sensor samples
  through the maths, the calibration, both landscape orientations and the
  arbiter. `tests/input_touch` learns the new control.
- Feel: tuned by the user on the Moto and the iPhone (the gate the ctest
  cannot give).
