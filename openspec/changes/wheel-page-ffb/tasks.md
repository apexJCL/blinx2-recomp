Toolkit work in `wt/wheel-ffb/xboxrecomp`, branch `input/wheel-ffb` off
`posix-host/portability` `38d5f8fa`. Cat work in `wt/wheel-ffb/cat`, branch
`wheel-ffb/spec`.

Mac rules for this change, while the Mac is under its disk floor:

- Build only the ctest targets you touch, in `build/posix-ctest`, with
  `export DEVELOPER_DIR=/Library/Developer/CommandLineTools`.
- Check `df -h /` before anything over 200 MB, and stop if free space would
  fall under 20 GB.
- No full `posix_ctest.sh` and no game build on the Mac until the
  orchestrator says the round has freed space.
- Game builds and runs go to the PC (`ssh <bench-host>-win`, `D:\bench` only,
  under `D:\bench\.bench-lock`, scratch `D:\bench\scratch\wheel-ffb-bench`).
  Never switch its boot.
- `SDL_AUDIODRIVER=dummy` for anything that runs on the Mac.

## Phase A: the pure core (D2, D3, D6 to D8, D11)

### 1. Wheel maths in `joy.c` (D1 to D5)

- [x] 1.1 `joy.h`/`joy.c`:
  - `centre` in `struct xbox_joy_bind`, and the per-side travel in
    `xbox_JoyAxisOut` for `full` mode. At centre 0 the output is bit for
    bit phase 1's.
  - `wheel_degrees` and `steer_mode` in `struct xbox_joy_dev_cfg`, and
    `struct xbox_joy_ffb_cfg` (D3) with its defaults.
- [x] 1.2 `xbox_JoyWheelDegreesDefault(vid, pid)` (the D2 table).
- [x] 1.3 `xbox_JoySteerAxis(d)`: the first `full` source on `left_x`, else
  on `right_x`, else -1.
- [x] 1.4 `xbox_JoyQualifies(info, d)` (D1).
- [x] 1.5 The angle, steer and lock conversions (D2), and the
  `input.steer_lock` fallback for an unset range (the config marks a range
  as set or not).
- [x] 1.6 The per-player wheel snapshot. `xbox_JoyFeed` publishes it under
  a sequence counter: present, angle, steer, lock, degrees, rate (smoothed
  over 50 ms) and seq. Steer is 0 while the port is filtered neutral; the
  core passes that in.
- [x] 1.7 The pedal calibration detector `xbox_JoyPedalCal*` (D4.1).
  Done: the detector and its tests; the Wheel page has no Pedals rows yet (9.2).
- [x] 1.8 `tests/input_joy` cases (D14).

### 2. The force model `src/input/ffb.h`, `ffb.c` (D6 to D8, D10)

- [x] 2.1 Types:
  - `struct xbox_ffb_cfg`, `struct xbox_ffb_frame` (the v17 layout),
    `struct xbox_ffb_out`, `struct xbox_ffb_effect` and
    `struct xbox_ffb_ops`;
  - the `XBOX_FFB_HW_*` caps and `XBOX_FFB_CAN_*`;
  - the `XBOX_FFB_MUTE_*` bits and the source letters.
- [x] 2.2 Device life:
  - `xbox_FfbOpen(ops, dev, player, cfg)` creates one effect per usable
    kind and runs each at 0. It sets autocentre 0 and gain 100.
  - `xbox_FfbClose`.
  - `xbox_FfbShutdown` stops all, restores autocentre to `ffb_centring`,
    and closes.
- [x] 2.3 Inputs, any thread, under `g_ffb_in` (copy only):
  - `xbox_FfbModFrame(player, f, now)`, `xbox_FfbJolt(player, force, ms,
    now)` (4 slots);
  - `xbox_FfbPadRumble(port, low, high)`;
  - `xbox_FfbTest(kind, now)`;
  - `xbox_FfbMute(bit, on)`;
  - `xbox_FfbClaim()` (one claimant) and `xbox_FfbSetConfig(key, cfg)`.
- [x] 2.4 `xbox_FfbTick(now)`, for each device:
  - the sources (mod, or the stale fade; pad when unclaimed or passed;
    base while nothing fresh drives; test);
  - the mute mask;
  - the D6 mapping by caps, with the emulated spring, damper and square
    vibration and their caps (0.6 and 0.5);
  - the clamp, then the strength, then invert;
  - `xbox_FfbApply` with the D8 deadbands and the periods.
- [x] 2.5 The scope ring (400 ticks: force, angle, vibration, mute) and
  `xbox_FfbScope(player, out, max)` for the menu and the overlay.
- [x] 2.6 `xbox_FfbCanMask(player)` for `wheel_read.ffb`, and
  `xbox_FfbDescribe(player, buf)` for the page's `Device` row
  ("constant force, spring (emulated), ...").

### 3. The recording device `src/input/ffb_rec.c` (D11.2)

- [x] 3.1 The ops over a buffered `FILE*`:
  - the caps from a `caps=` string;
  - the CSV header and one row a tick, with the `ops` field;
  - flushed each second and at close;
  - a 64 MB cap with one `[FFB]` line.
- [x] 3.2 `xbox_FfbRecTorque(dev, angle, rate)`: the torque the hardware
  would make, with the device-side spring and damper when the caps have
  them. This is for the virtual wheel's physics.
- [x] 3.3 The phantom: a force device on player 1 whose angle is the
  title's left stick X, as a 900-degree wheel. It is opened by
  `input_core.c` when `ffb_fake` has `;phantom` and no bound wheel is open,
  and closed when one opens.

### 4. The virtual wheel's script and physics `src/input/joy_vwheel.c` (D11.1)

- [x] 4.1 The parser:
  - `device`, `physics`, and the steps `steer`, `throttle`, `brake`,
    `buttonN`, `hatN`, `hands` and `@end`, with `~ramp`;
  - the ms or `g<poll>` clock, one per script;
  - errors with line numbers.
- [x] 4.2 The `=dfgt` and `=g29` presets: ids, name, counts, degrees, and
  the in-memory bindings.
- [x] 4.3 `xbox_VWheelStep(vw, now, polls, torque_fn)`: the axes, buttons
  and hats to set, the hands-on spring to the target, and the hands-off
  integration (J, b, T_max), clamped at ±degrees/2.

### 5. `tests/input_ffb` (D14)

- [x] 5.1 The cases listed in D14 for `input_ffb`, including the
  closed-loop checks with 2 to 4. Add it to `tests/CMakeLists.txt` and
  `tests/posix_ctest.sh`'s list, and add `docs/reset-statics.md` rows for
  the new statics.

## Phase B: config and env (D3, D13)

- [x] 6.1 `enhance_joy.c`:
  - the per-device keys (`wheel_degrees`, `axisN_centre`, `steer_mode`,
    `ffb*`): layering, clamps, lines;
  - `input.ffb` with `enhance_cfg_bind_env` (`RECOMP_INPUT_FFB`);
  - `input.steer_lock`;
  - `overlay.ffb_scope`;
  - the dirty and Save lists gain the new keys;
  - publish to `joy.c` and `ffb.c`.
- [x] 6.2 `recomp_env.h` rows:
  - `INPUT_FFB` (CONFIG);
  - `JOY_VIRTUAL` (DEBUG, alias `RECOMP_JOY_VIRTUAL`);
  - `FFB_FAKE` (DEBUG, alias `RECOMP_FFB_FAKE`);
  - `FFB_TRACE` (TRACE `ffb`).
- [x] 6.3 `tests/enhance_joy` cases (D14).
- [x] 6.4 Cat `docs/env.md`:
  - the four rows;
  - the counts in the header;
  - the `input.ffb`, `input.steer_lock` and `overlay.ffb_scope` rows in
    the config table.

  Check with cat's `test_env_doc`.

## Phase C: SDL hosts (D6 to D8, D11.1, D12)

- [x] 7.1 `src/input/ffb_sdl.c` (POSIX, SDL):
  - init `SDL_INIT_HAPTIC` on the first wanted open only;
  - `SDL_IsJoystickHaptic`, `SDL_OpenHapticFromJoystick`, and the caps
    from `SDL_GetHapticFeatures` and `SDL_HapticEffectSupported`;
  - the effects (constant on `SDL_HAPTIC_STEERING_AXIS`, spring, damper,
    sine, left/right), `SDL_HAPTIC_INFINITY`, created once;
  - the `SDL_RumbleJoystick` fallback under the joystick's rumble cap;
  - autocentre and gain;
  - the ops table.
- [x] 7.2 The force thread:
  - 100 Hz while any device has a force output;
  - start at the first open, join at the last close;
  - locks `g_ffb_in` then `g_ffb_dev`, never `g_slot_lock`;
  - reads the steering axis with `SDL_GetJoystickAxis`.
  Done in `ffb_host.c` (every host), not `ffb_sdl.c`: the phantom needs the
  thread on Windows too.
- [x] 7.3 `xinput_device.c`:
  - `joy_open` attaches a force output (SDL, or the recording device under
    `ffb_fake`) for a bound device with `input.ffb` and `ffb` on;
  - `joy_close` detaches it first (haptic before joystick);
  - a config change re-checks attachment on the next rescan.
- [x] 7.4 Mutes and stops:
  - an SDL event watch for focus lost and gained;
  - `xbox_HostLifecycleHook` for suspend;
  - `recomp_exit_hook_add` and `xbox_InputShutdown` call
    `xbox_FfbShutdown`.
- [x] 7.5 `input_core.c` `xbox_InputSetState`:
  - hand the levels to `xbox_FfbPadRumble`;
  - `ERROR_SUCCESS` for a wheel-only port whose force device took them
    (D10);
  - pass the neutral-filter state into the wheel snapshot (1.6);
  - the phantom (3.3).
- [x] 7.6 `src/input/joy_virtual_sdl.c`:
  - `joy_virtual` attaches at `start_sdl`, with the `Rumble` callback;
  - steps on the pumping thread (`xbox_InputSdlPadSync`, or the poll
    thread headless);
  - the preset bindings in memory when no file has the key;
  - `ffb_fake` defaults to `<user dir>/logs/ffb-<time>.csv`;
  - `@end` with `pad_quit`.
- [x] 7.7 `tests/input_joy_sdl` cases (D14). Keep `tests/input_hotplug_sdl`
  passing unchanged.
  Done as a new `tests/input_ffb_sdl` (the env keys must be set before SDL
  starts); `input_joy_sdl` and `input_hotplug_sdl` pass unchanged.

## Phase D: mod API v17 (D9, D10)

- [x] 8.1 `mod.h`:
  - `XBOX_MOD_API_VERSION 17u`;
  - the v17 block with `struct xbox_wheel_state`, `struct xbox_ffb_frame`,
    the flags and the five entries, with comments as in D9 and D10;
  - the header's version list.
- [x] 8.2 `mod.c`:
  - `wheel_direct` and `ffb_claim`, init only, recorded per mod and
    dropped when the mod fails init;
  - `wheel_read` from the snapshot;
  - `ffb_set` and `ffb_jolt` into the model;
  - a mod turned off live stops being stale-checked: its claim stays and
    its forces fade.
- [x] 8.3 The Wheel page asks `xbox_mod_wheel_direct_offered()` for the
  `Steering mode` row. `steer_mode = auto` resolves through it.
- [x] 8.4 `tests/enhance_mod` v17 cases. Bump the pinned versions in
  `tests/input_actions`, `tests/mod_guest_call` and `tests/mod_status`.
- [x] 8.5 `docs/runtime/config.md` "Mods": the v17 entries, with a short
  example mod (`on_frame` → `ffb_set` with a spring and a force from a
  value).

## Phase E: the menu (D1, D4, D11.3)

- [x] 9.1 `enhance_menu.c`:
  - `PAGE_WHEEL` appended after `PAGE_START`, rail order after Controls;
  - `page_shown` (D1);
  - the intro line "Your steering wheel: rotation, pedals and force
    feedback";
  - listen (`xbox_JoyListen`) while the page shows, as the device page
    does.
  Done; the intro reads "Your wheel: its rotation, the steering lock, its
  centre and the forces you feel." (no pedal rows yet).
- [ ] 9.2 `wheel_rows()`:
  - the picker and the live rows;
  - Setup through `CAP_JOY`;
  - Rotation (degrees ↔ range, centre, dead zone in degrees, mode);
  - Pedals (calibration, dead zones);
  - Force feedback (rows by caps, invert, scope, tests, Device).
  Partly (8ae2297a): Device, Wheel rotation, Steering lock, Set centre, the
  live angle, Steering mode and the force rows (by caps, invert, scope
  switch, tests, Device line). Open: Setup through `CAP_JOY`, the dead zone
  in degrees, mode, and the Pedals rows (calibration, dead zones).
- [ ] 9.3 The Controls device page hands the steering and pedal tuning rows
  of a qualifying device to the Wheel page (D4, "Coexistence").
- [ ] 9.4 The scope in the `extra` block (`draw_wheel_scope`, in the style
  of `draw_graph`), frozen while the game's forces are muted, live with
  tests.
- [x] 9.5 `enhance_menu_open` and close set and clear
  `XBOX_FFB_MUTE_MENU`.
- [ ] 9.6 The overlay strip `NV2A_OVL_FFB` behind `overlay.ffb_scope`
  (sizes in `nv2a_overlay.c` beside `NV2A_OVL_PADREC`).
- [x] 9.7 `tests/enhance_menu` cases (D14).

## Phase F: docs

- [ ] 10.1 `docs/runtime/config.md`:
  - "Input: the Wheel page and force feedback": the keys, the degrees
    maths, the fallbacks, safety, the platforms table;
  - "No wheel?": `joy_virtual`, `ffb_fake` and the scope, with an example
    command line;
  - the tester's checklist (D11.4).
  Partly (0280d2cc): the keys, the degrees maths, the fallbacks, the mutes,
  the hosts and the no-wheel keys. Open: the tester's checklist (D11.4) and
  an example command line.
- [x] 10.2 `src/input/README.md`: a "Force feedback" section (the model,
  the ops, the thread, the locks).
- [x] 10.3 Cat `scripts/ffb_csv.py` (stdlib; PNG only when matplotlib is
  importable) and `scripts/test_ffb_csv.py`. Gates: `uv run pytest
  scripts`, ruff.
  Done without the PNG: a summary and a column printer.

## Phase G: gates and the no-wheel runs

- [x] 11.1 Mac: build and run the touched ctest targets only (`input_ffb`,
  `input_joy`, `enhance_joy`, `input_joy_sdl`, `input_hotplug_sdl`,
  `enhance_menu`, `enhance_mod`, `input_actions`, `mod_guest_call`,
  `mod_status`, `pad_map`, `input_tilt`, `input_touch`), plus
  `reset_statics`. The full `posix_ctest.sh` waits for disk room.
- [ ] 11.2 PC (Windows): the toolkit builds in the Windows leg (the pure
  core, `ffb_rec.c`, the phantom). A BLiNX 2 golden on D3D11 checks stock
  is unchanged (`RECOMP_HOST_PAD=0`).
- [ ] 11.3 The no-wheel scenario on an SDL host, once one is free: the Mac
  after the round frees disk, or the Linux/Proton host when the user boots it. Never
  switch the boot for it. Use Auto Modellista with
  `RECOMP_JOY_VIRTUAL=@lap.joy` and `RECOMP_FFB_FAKE=...;caps=constant`:
  - the Wheel page shows the DFGT;
  - a test pull lands in the CSV;
  - the menu mutes;
  - hands off returns the wheel to centre;
  - `ffb_csv.py` reads the file.

  Record the run in `notes/wheel-ffb/`.
- [ ] 11.4 PC (Windows), phantom: the same force path from a pad script
  (`RECOMP_FFB_FAKE=...;phantom`). This is where the tracker item's mod is first
  checked.
- [x] 11.5 Merge note in `wt/wheel-ffb/NOTES.md`: the squash messages, the
  gates run and not run, and the tester's checklist.

## Phase H: pre-merge review fixes (review of 2026-12-08)

This change merges partial: tasks 9.2, 9.3, 9.4, 9.6 and 10.1 stay open
(the Setup and Pedals rows, the hand-over of the tuning rows from the
Controls device page, both scopes' drawing, the tester's checklist), and
the Force scope row is hidden until 9.4 lands.

- [x] 13.1 `input.ffb = false` and a device's `ffb = false` open no force
  device; turning forces off at runtime detaches with the autocentre
  given back; the Wheel page keeps the switch while off.
  `tests/input_joy_sdl`: no device and no thread while off.
- [x] 13.2 Every close but an unplug gives the autocentre back at
  `ffb_centring` (`xbox_FfbClose(h, restore)`), the listen-only close
  included. `tests/input_ffb`, `tests/input_joy_sdl`.
- [x] 13.3 The hardware spring and damper in the axis' units
  (`xbox_JoySteerToAxis`), and `ffb_invert` off the hardware centre (D6).
  `tests/input_joy` round trips, `tests/input_ffb` map.
- [x] 13.4 The runaway guard (D6). `tests/input_ffb` closed loop: a
  reversed motor caught, a correct release and a hand cranking to the
  lock not.
- [x] 13.5 The wheel snapshot cleared when a config swap removes the joy
  hook; the snapshot's writers serialised (the phantom and a bound wheel
  on player 1). `tests/input_joy`.
- [x] 13.6 The Force scope row hidden, `overlay.ffb_scope` out of the docs
  until 9.4 and 9.6 land.
- [x] 13.7 Nits: a failed effect create clears its cap; the test pulse on
  the page's wheel only; typed non-wheels never qualify (D1); a device
  with no force output tried once per open or player; the exit stop
  tries the locks when the force thread did not stop; the pad rumble's
  lack of a timeout documented (D7).
- [ ] 13.8 Owed to a real wheel: the force's sign per driver, the runaway
  guard's two thresholds on a DFGT, and the firmware spring's stiffness
  after the axis gain (`g` can reach 3 with a short lock).
- Not done: a mod API owner check in `ffb_set` and `ffb_jolt`. The v17
  calls carry no caller and the ABI is pinned, so only `ffb_claim` knows
  the mod; a later API version can pass `m`.

## Later (not this change)

- [ ] 12.1 Windows joysticks and forces through SDL3.
- [ ] 12.2 Setting the hardware rotation range (Linux sysfs, with a udev
  rule).
- [ ] 12.3 Wheel buttons as host actions and menu navigation
  (`input-wheel` 8.2).

## Open questions (recommended answers; the orchestrator or user decides)

- **Q1. Default `steer_mode`.** Recommended: `auto` (direct when the game
  offers it). Binding a wheel is the opt-in, and the pad path is what the
  game mod exists to fix. Alternative: `pad`, the strict reading of
  "opt-in features default off".
- **Q2. Default strength 75 and centring 30.** Recommended: keep them, and
  let the tester revise them.
- **Q3. Mute game forces while the menu is open.** Recommended: yes (D7).
  The guest runs on with a neutral pad.
- **Q4. The no-wheel SDL game run (11.3) needs an SDL host with disk.**
  Recommended: the Mac after release round 29 frees space, else wait for a
  the Linux/Proton host session. The phantom (11.4) covers the force path on Windows
  meanwhile.
- **Q5. One force driver per game.** Recommended: yes. `ffb_claim` refuses
  a second claimant, so a player's strength means one thing.
