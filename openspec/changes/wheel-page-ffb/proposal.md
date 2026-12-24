## Why

On 2026-12-08 a player with a Logitech Driving Force GT asked on Reddit for
force feedback in Auto Modellista. Only the PS2 and GameCube releases had it
(the GT Force). The user filed epic the tracker item: full wheel support. The user's
words: "probably the steering wheel will require its own settings page", and
"Just get started, and I don't own a physical wheel".

Phase 1 of wheels (openspec change `input-wheel`, toolkit
`147a33a9`) lets a wheel drive a Duke pad. It lists SDL joysticks that are
not gamepads, binds them per axis in `[input.joy.<vid>_<pid>]`, and tunes
them in the Controls page's "Wheels and joysticks" group. That change left
three gaps, which this change fills:

- **No wheel settings.** Rotation, centre and pedal calibration are spread
  over generic axis rows, as fractions of travel. A wheel player thinks in
  degrees ("900 degrees, 270 of lock").
- **No force feedback.** `input-wheel` task 8.1 deferred it. The pad's
  rumble never reaches a wheel, and a game mod has no way to drive forces.
- **Steering goes through the pad's stick.** The Xbox game's steering is
  tuned for a thumbstick (curve, dead zone, smoothing), so a wheel feels
  numb or twitchy. A game mod could read the wheel's angle and steer
  straight from it, but the toolkit has no hook for that.

This change is the toolkit side of the tracker item (the Wheel page) and the tracker item
(force feedback output). It also fixes the contract that the Auto Modellista
items rely on: the tracker item (direct steering) and the tracker item (the force feedback
mod).

**Nobody on the team owns a wheel.** Every piece is built and checked
without one: a virtual wheel, a recording force feedback device and a force
scope (design D11). The feel is tuned later by a tester with a real wheel.

## What Changes

Toolkit (`posix-host/portability`), game-agnostic. It builds on
`input-wheel` (the bindings, the axis maths D5, the device keys D4 and the
menu capture D7) and changes none of it for devices that are not wheels.

- **A Wheel page in the menu** (`PAGE_WHEEL`, its own rail section). It is
  shown when a wheel is listed or bound (D1). The page has:
  - a device picker, and a live view of steering (in degrees and percent),
    pedals and buttons;
  - capture shortcuts for the steering, throttle and brake bindings;
  - the wheel's rotation and the steering lock, in degrees;
  - "Set centre" and pedal calibration;
  - the steering mode, Pad or Direct (Direct only when a game offers it);
  - the force feedback rows (strength, centring spring, spring, damper,
    rumble, direction) and test pulls. These rows are hidden when the
    device has no force feedback;
  - the force scope.

  The Controls page's device page hands the steering and pedal tuning rows
  of a wheel to the Wheel page, and keeps the generic rows for every other
  axis and device.
- **Wheel settings per device**, in the same `[input.joy.<key>]` table as
  the bindings: `wheel_degrees`, `axisN_centre`, `steer_mode` and the
  `ffb*` keys (D3). The steering lock is not a new key: it is the steering
  axis's existing `axisN_range`, shown in degrees. A game can set a
  default lock in its `config.default.toml` (`input.steer_lock`).
- **Force feedback output** (`src/input/ffb.c`, pure; `ffb_sdl.c`, SDL
  hosts; `ffb_rec.c`, the recording device):
  - effects through SDL3 haptics: constant force on the steering axis,
    spring, damper, and a sine or left/right rumble;
  - fallbacks by what the device can do. A missing spring or damper is
    computed in software into the constant force. Rumble falls back to
    `SDL_RumbleJoystick`;
  - effects are created once at open and updated only when they change,
    from a 100 Hz force thread;
  - forces stop on the menu, focus loss, suspend, exit, unplug and a stale
    game (D6 to D8).
- **The default with no game mod:** the Xbox pad rumble the game asks for
  reaches a wheel on the same player as wheel rumble, plus a light centring
  spring in place of the wheel's own autocentre.
- **Mod API v17** (`mod.h`): `wheel_direct`, `wheel_read`, `ffb_claim`,
  `ffb_set`, `ffb_jolt` (D9, D10). With these a game mod steers from the
  wheel's angle and drives the forces each frame, scaled by the player's
  strength.
- **No-wheel verification** (D11):
  - `RECOMP_JOY_VIRTUAL`: an SDL virtual wheel with a real wheel's vendor,
    product and axes, played from a script, with a hands-off mode in which
    the forces turn it;
  - `RECOMP_FFB_FAKE`: a recording device that writes every force and
    effect operation to a CSV, with chosen capabilities and an optional
    phantom wheel for hosts with no SDL joysticks (Windows);
  - an on-screen force scope.
- **Config and env:**
  - `input.ffb` (`RECOMP_INPUT_FFB`): a kill switch, on by default, neutral
    without a bound wheel;
  - debug rows `joy_virtual` and `ffb_fake`;
  - trace flag `ffb`;
  - `input.steer_lock` (config only);
  - `overlay.ffb_scope` (config only).
- **Docs:** `docs/runtime/config.md` "Input: the Wheel page and force
  feedback", `src/input/README.md` "Force feedback", and the mod API v17
  section in `mod.h` and config.md's "Mods".

Cat (`main`): this spec, and the `docs/env.md` rows for `RECOMP_INPUT_FFB`,
`joy_virtual`, `ffb_fake` and the `ffb` trace flag.

No CLI change. Auto Modellista's mods are separate
work on the AM repo, against the v17 contract below.

## Impact

- **Stock and the goldens: unchanged.** Goldens set `RECOMP_HOST_PAD=0`,
  which keeps every joystick out. With no joystick open:
  - haptics are never initialised (`SDL_INIT_HAPTIC` happens only when a
    bound wheel opens with `input.ffb` on);
  - the force thread never starts;
  - `xbox_InputSetState` takes the same path as before;
  - the mod API v17 entries answer "no wheel".
- **Pads: unchanged.** Pad rumble stays on `SDL_RumbleGamepad`. Wheel
  rumble is added only for a bound wheel feeding the same player.
- **Hosts:**
  - **Linux and the Deck (native)**: full support. The in-kernel Logitech
    driver gives constant force only, so spring and damper are emulated.
  - **macOS**: force feedback only with the maker's ForceFeedback plugin.
    Without one, the rows are hidden and the page says why.
  - **Android**: rumble at most.
  - **iOS**: no wheels (as in `input-wheel`).
  - **Windows**: no joystick path until the tracker item (SDL3 on Windows, queued
    after release round 29). XInput wheels keep pad rumble only. The pure
    model, the recording device and the phantom wheel do work there.
- **Mod API 16 → 17.** The entries are appended, and a mod checks `size`
  before it uses them. Three ctests pin the version number and are bumped
  (`input_actions`, `mod_guest_call`, `mod_status`).
- **Tests:**
  - `tests/input_ffb` (pure: the model, the fallbacks, safety, the
    recording device, the virtual wheel's script and physics);
  - new cases in `tests/input_joy`, `tests/enhance_joy`,
    `tests/input_joy_sdl`, `tests/enhance_menu` and `tests/enhance_mod`.
- **Feel:** a real-wheel test is owed to a tester (D11.4). The user has no
  wheel. The Reddit DFGT owner may test a release.
