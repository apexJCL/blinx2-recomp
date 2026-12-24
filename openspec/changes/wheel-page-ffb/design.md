## Context

This change builds on `input-wheel` (toolkit `147a33a9`, mod API
v16 at `38d5f8fa`). What it already provides:

- **`src/input/joy.c`** (pure):
  - the binding model, with one target per source;
  - the axis maths (D5): modes `full`, `pedal`, `upper` and `lower`, plus
    `range`, `dead_zone`, `min` and `invert`;
  - the per-axis merge onto a Duke pad;
  - the config in force (`xbox_JoySetConfig`);
  - `xbox_JoyFeed`, the hook that `input_core.c`'s `probe` calls on the
    poll thread;
  - the capture detector (`xbox_JoyCapture*`).
- **`xinput_device.c`, SDL branch:**
  - `g_joy[]` lists every SDL joystick that is not a gamepad, and opens it
    only while `xbox_JoyWanted` (a binding, or the menu listening);
  - opening and closing run on the thread that pumps SDL, under
    `g_slot_lock`;
  - reads are `joy_read` (the poll thread, with the lock) and `joy_peek`
    (the menu, a try-lock);
  - the device key is `<vvvv>_<pppp>`;
  - the type is `SDL_GetJoystickTypeForID`.
- **Pad rumble:** `xbox_InputSetState` → backend `set_state` →
  `xbox_rumble_gate` → `SDL_RumbleGamepad`, renewed every second. The
  Windows branch has no joysticks (DirectInput was phase 2, now superseded
  by the tracker item, SDL3 on Windows).
- **The menu** (`enhance_menu.c`):
  - "Wheels and joysticks" on the Controls page, with `R_JOY` rows;
  - a device page (`s_joy_key`, `joy_rows`) with `R_JOYP` rows `JK_*`,
    capture `CAP_JOY` and a live `Now` row;
  - pages are an enum with `page_shown()`;
  - the Stats page draws a graph in the layout's `extra` block
    (`draw_graph`, `MENU_U_GRAPH`);
  - while the menu is open the title reads a neutral pad, and the guest
    keeps running.
- **The mod API** (`mod.h`, v16):
  - `size`-checked appended entries;
  - `on_frame` runs on the guest's thread;
  - the precedent for a small input entry is v15's `tilt_recentre` and
    `tilt_gate`.
- **Host events:**
  - `host_lifecycle.h` (`xbox_HostLifecycleHook`) for suspend and resume;
  - SDL focus events, which the keyboard, mouse and touch sources already
    watch (`SDL_EVENT_WINDOW_FOCUS_LOST`);
  - `recomp_exit_hook_add` for exits through a window;
  - `xbox_InputShutdown`.
- **SDL3 haptics** (3.2 is the floor in `src/input/CMakeLists.txt`; the Mac
  has 3.4.18):
  - opening: `SDL_IsJoystickHaptic`, `SDL_OpenHapticFromJoystick`,
    `SDL_GetHapticFeatures`;
  - effects: `SDL_HapticEffectSupported`, `SDL_CreateHapticEffect`,
    `SDL_UpdateHapticEffect`, `SDL_RunHapticEffect`,
    `SDL_StopHapticEffects`, `SDL_DestroyHapticEffect`;
  - gain and autocentre: `SDL_SetHapticGain`, `SDL_SetHapticAutocenter`;
  - effect types: `SDL_HAPTIC_CONSTANT`, `SINE`, `SPRING`, `DAMPER`,
    `LEFTRIGHT`; direction type `SDL_HAPTIC_STEERING_AXIS`; length
    `SDL_HAPTIC_INFINITY`;
  - joystick rumble: `SDL_RumbleJoystick`, gated by
    `SDL_PROP_JOYSTICK_CAP_RUMBLE_BOOLEAN`.
- **SDL virtual joysticks** (`SDL_AttachVirtualJoystick`): the virtual
  device has no SDL haptic, but its `Rumble` callback receives
  `SDL_RumbleJoystick`.

The Auto Modellista JP handling mod (`am/src/jp_handling/jp_mod.c`,
`pre_steering`) shows how a game mod steers. It hooks the game's
`steering_func`, decodes the controller (`steer_input`: the pad, the raw
stick, and whether the slot is the Xbox wheel device `JP_XBOX_WHEEL`), runs
its own steering and writes the lock (`XB_STEER_LOCK`). Direct steering
 needs one more input there: the wheel's angle, straight from the
host. That is `wheel_read` (D9).

## Goals / Non-Goals

Goals:

- A Wheel page where a wheel player sets up and tunes their wheel in
  degrees, with live feedback.
- Force feedback on SDL hosts, through the device's own effects or
  emulated ones:
  - by default, the game's pad rumble;
  - with a game mod, forces from the game's physics.
- A mod contract for direct steering and per-frame forces, clamped by the
  player's settings.
- Forces that are never left on: stopped on every exit path the process
  controls.
- Everything checkable without a wheel.

Non-goals:

- Windows joysticks and force feedback. DirectInput
  (`input-wheel` D9) is superseded and stays unbuilt.
- Setting the wheel's hardware rotation range (Linux sysfs `range`,
  Logitech G HUB). SDL has no API for it, and writing sysfs needs a udev
  rule. The page tells the player to match the driver's range (D2).
- Wheel buttons as host actions or menu navigation (`input-wheel` 8.2).
- Game-specific forces in the toolkit. These belong to game mods (AM:
  the tracker item).
- Tuning the feel (owed to a tester, D11.4).

## Decisions

### D1. When the Wheel page shows, and which device it shows

A device **qualifies as a wheel** when either:

- it is listed and SDL types it `SDL_JOYSTICK_TYPE_WHEEL`
  (`XBOX_JOY_TYPE_WHEEL`), bound or not; or
- SDL leaves it untyped ("other", as it does many wheels) and its config
  binds a `full`-mode axis to `left_x` or `right_x`.

A device SDL types as a flight stick, throttle, arcade stick or gamepad
never qualifies, however it is bound (review of 2026-12-08): a
force-feedback flight stick bound on Left X under `input-wheel` would
otherwise get autocentre 0, a centring spring and the pad rumble.

`PAGE_WHEEL` ("Wheel") is shown in the rail when at least one listed or
bound device qualifies. It goes after Controls in the rail order. It is
appended to `enum page` after `PAGE_START`, so the numbers that tests and
`enhance_menu_page_shown` use stay the same. Hidden otherwise, so a
pad-only player never sees it. On Windows nothing is listed until
The tracker item, so the page never shows there.

Why its own section and not a deeper Controls sub-page: the user asked for
"its own settings page". A wheel's settings also outgrow the device page:
the live view, the degrees and the force feedback rows. And a section is
one press away from the rail.

**Device picker:** the first row, `Wheel` (a choice), lists the qualifying
devices by name. It is shown only with two or more. The default is the
first bound one, else the first listed. The choice lives in the menu's
session only (`s_wheel_key`) and is not saved: two wheels at once is rare.

**Steering axis** of a device: the first source (lowest index) bound in
`full` mode to `left_x`, else to `right_x`. There is no key for it: the
binding already says it. With none bound, the page offers the capture
shortcut first (D4).

### D2. Rotation in degrees, with one source of truth

Two numbers, both lock to lock:

- **Wheel rotation**, `wheel_degrees` (per device, 90 to 2520, step 10).
  It is the physical range the axis covers end to end, so one axis unit is
  `wheel_degrees / 65535` degrees. The default comes from a small built-in
  table by vendor and product (`xbox_JoyWheelDegreesDefault`). The table
  follows the Linux `hid-lg4ff` device table:

  | Device | vid:pid | Degrees |
  |---|---|---|
  | Driving Force GT | 046d:c29a | 900 |
  | G25 | 046d:c299 | 900 |
  | G27 | 046d:c29b | 900 |
  | G29 | 046d:c24f | 900 |
  | Driving Force Pro | 046d:c298 | 900 |
  | G920 | 046d:c262 | 900 |
  | G923 | 046d:c266, c267 | 900 |
  | Driving Force, GT Force, or a DFGT in compatibility mode | 046d:c294 | 270 |
  | anything else | | 900 |

  The help says to set the driver's range to the same value (G HUB, or
  `/sys/.../range` on Linux). The toolkit cannot set it (non-goal), and a
  mismatch only scales the angle.
- **Steering lock**: how far the wheel turns for full game lock. **It is
  the steering axis's existing `axisN_range`**, shown and edited in
  degrees: `lock = range * wheel_degrees`, from 40 degrees to
  `wheel_degrees`, step 10. Pad mode already uses `range` as its
  saturation (`input-wheel` D5), so keeping it as the only stored value
  means:
  - the Controls page's Range row and the Wheel page's Steering lock row
    never disagree;
  - a config written by phase 1 keeps its feel;
  - direct mode (D5) uses the same lock.
- **A game's default lock:** `input.steer_lock` (degrees, 0 = none, 0 to
  2520; config only). When no file sets the steering axis's `axisN_range`,
  the range in force is `steer_lock / wheel_degrees`, clamped as `range`
  is. A game tuned for a short stick throw ships, for example, 360 in its
  `config.default.toml`. There is no per-game code. Key name: `[input]`
  already has `wheel_*` keys for the **mouse** wheel (`wheel_pulse_ms`), so
  the wheel's keys say `steer_` or live in `[input.joy.*]`.

**The angle:** with `c` the centre (D4) and `v` the raw axis reading,
`angle_deg = (v - c) / 65535 * wheel_degrees`, with invert applied. Right
is positive. **The normalised steer:** `steer = clamp(angle_deg / (lock /
2), -1, 1)`, after the axis's dead zone, which is shown in degrees on this
page.

### D3. Per-device keys

The keys live in the same `[input.joy.<key>]` table as the bindings. They
are single keys: the highest file wins, as `player` and `as` do
(`input-wheel` D6). Errors are `[INPUT] config error:` lines. Out of range
values are clamped with a line.

| Key | Type | Default | Meaning |
|---|---|---|---|
| `wheel_degrees` | int 90..2520 | table (D2) | physical lock to lock |
| `axisN_centre` | int -32768..32767 | 0 | the raw reading that is straight ahead; `full` mode only, decided with its source as `_range` is (`input-wheel` D6) |
| `steer_mode` | `auto`, `pad`, `direct` | `auto` | D5 |
| `ffb` | bool | true | force feedback for this device |
| `ffb_strength` | int 0..100 | 75 | master gain, percent of the device's maximum |
| `ffb_centring` | int 0..100 | 30 | the base spring when nothing else drives (D7) |
| `ffb_spring` | int 0..100 | 100 | scales a game mod's spring |
| `ffb_damper` | int 0..100 | 100 | scales a game mod's damper |
| `ffb_rumble` | int 0..100 | 60 | scales rumble, from the pad or a mod |
| `ffb_invert` | bool | false | the force's direction reversed |

- `ffb_invert` exists because SDL's steering-axis sign has not been checked
  on a real Logitech wheel by anyone here. The test pulls (D4) make a wrong
  sign obvious in one press.
- Global keys:
  - `input.ffb`: bool, default `true`, `RECOMP_INPUT_FFB`. A kill switch:
    `false` opens no haptics and sends no rumble to a joystick.
  - `input.steer_lock` (D2).
  - `overlay.ffb_scope`: bool, default `false` (D11.3).
- Why the default strength is 75: a direct-drive base at 100% of its
  maximum can hurt a wrist. 75 is a common default in PC racing games. A
  DFGT is weak enough that players raise it.
- Why the default centring is 30: it replaces the wheel's own autocentre
  (D7) at a light pull.

`enhance_joy.c` parses the keys into `struct xbox_joy_dev_cfg`:

- new fields `wheel_degrees`, `steer_mode` and `struct xbox_joy_ffb_cfg ffb`;
- new field `centre` in `struct xbox_joy_bind`.

A raw `v` maps through `v - centre`. Each side's travel is scaled to its
own end (`32767 - centre` and `32768 + centre`), so full lock still reads
±1 after a centre shift. `xbox_JoyAxisOut` gains this step for the `full`
mode. At `centre = 0` it is the phase-1 maths exactly, so phase-1 tests and
configs are unchanged.

### D4. The page's rows

The page is built in `wheel_rows()`. The kinds are `R_WHEEL` with `WK_*`
refs, in the same style as `R_JOYP`/`JK_*`. Groups:

1. **Wheel** (picker, D1). Info rows, refreshed live
   (`LIVE_DRAW_MS`):
   - `Steering`: `-123° (27% left)`;
   - `Throttle 0%`, `Brake 0%`;
   - `Buttons`: the held button numbers.

   They are read through `xbox_InputJoyPeek`, as the Controls page's `Now`
   row is.
2. **Setup**: `Steering`, `Throttle`, `Brake`. A on a row starts the
   existing `CAP_JOY` capture for the target `left_x`, `right_trigger` or
   `left_trigger`, with the same prompts and inference (`input-wheel` D7).
   The value shows the bound source, or `-`.
3. **Rotation**:
   - `Wheel rotation`: `wheel_degrees`.
   - `Steering lock`: `axisN_range` in degrees (D2). Its help says: "The
     wheel's turn for full lock in the game. A game tuned for a pad often
     feels right at 270 to 360".
   - `Steering dead zone`: degrees, stored as `axisN_dead_zone`.
   - `Set centre`: an action row. "Hold the wheel straight and press A".
     It takes the current raw reading into `axisN_centre`. The status line
     shows the offset in degrees.
   - `Steering mode`: `Pad` or `Direct` (D5). The row is shown only when
     a game mod registered `wheel_direct`. Otherwise an info row reads
     "Steering: through the pad's stick".
4. **Pedals**:
   - `Calibrate pedals`: an action row, "Press each pedal all the way,
     then let go" (D4.1).
   - `Throttle dead zone` and `Brake dead zone`: the bound pedal axes'
     `axisN_dead_zone`.
5. **Force feedback**. Shown when the device has a force output (D6),
   which includes the recording device. Otherwise one info row: `Force
   feedback: not available`, with the reason (no haptic driver, or
   `input.ffb` off). With the device's `ffb` off it has no force device
   (D7), so the section is the `Force feedback` switch alone, and turning
   it on attaches at the next scan. The rows:
   - `Force feedback` (on or off);
   - `Strength`, `Centring spring`, `Spring`, `Damper`, `Rumble`. A row the
     device cannot express, even emulated, is hidden. A rumble-only device
     keeps `Strength` and `Rumble`;
   - `Force direction`: Normal or Reversed;
   - `Force scope in game`: `overlay.ffb_scope`. Hidden until the scope
     draws (tasks 9.4, 9.6; review of 2026-12-08): a switch that changes
     nothing on screen is not shown, and the key stays out of the docs;
   - three action rows: `Test: pull left`, `Test: pull right`, `Test:
     rumble`. Each plays a 1 s effect through the whole pipeline (D6, the
     `test` source) at the player's strength, on the page's wheel only, so
     a wrong sign or a dead driver shows at once;
   - info row `Device`: what it does, for example "constant force, spring
     (emulated), damper (emulated), rumble", or "rumble only".
6. **The scope** (D11.3): drawn in the layout's `extra` block under the
   rows, as the Stats graph is.

Changes apply at once (`xbox_JoySetConfig`, as phase 1 does) and are saved
by the menu's Save as differences. The dirty state per device follows the
phase-1 `enhance_joy_dirty`, which gains the new keys.

**Coexistence with the generic rows.** For a device that qualifies (D1),
the Controls page's device page drops the tuning rows (`Mode`, `Range`,
`Dead zone`, `Min output`, `Invert`) of its steering axis and of the axes
bound to `right_trigger` and `left_trigger` in `pedal` mode. In their place
is one info row: "Tuned on the Wheel page". Every other axis, the bindings
themselves, and every non-wheel device keep the phase-1 rows unchanged.
`Min output` and `Invert` of the steering axis stay reachable on the Wheel
page under Rotation, labelled `Min output (pad mode)` and `Invert
steering`.

Why: the tracker item asks that pedal calibration "moves from the generic axis
rows, which stay for non-wheel joysticks". Two pages editing one key would
be correct, but a player tuning a wheel should find one place.

#### D4.1 Pedal calibration

A pure detector, `xbox_JoyPedalCal*` in `joy.c`. For 8 s, or until A, it
tracks each bound pedal axis's rest at the start (the median of the first
100 ms), its noise at rest, and its furthest point. When it ends:

- `axisN_dead_zone = clamp(noise + 1%, 0.5%, 10%)` of the travel;
- `axisN_range = clamp(0.98 * furthest travel, dead + 0.05, 1)`. A pedal
  that never reaches its end still gives full output when pressed to the
  floor.

A pedal not pressed past a quarter of its travel is left alone, and the
status line names it. Esc or B cancels and changes nothing.

### D5. Steering mode: pad or direct

- **pad** (phase 1): the steering axis writes the stick through `range`,
  `dead_zone` and `min`. The game reads the stick as for a pad.
- **direct**: the stick is still written exactly as in pad mode, so menus
  and any game screen keep working with the wheel. In addition, a game mod
  that registered `wheel_direct` (D9) reads `wheel_read().steer` and
  `angle_deg`, and steers the car from them past the game's stick curve,
  in its own hook. The toolkit only reports the mode. It never decides
  which game code to bypass.
- **auto** (default): direct when a game mod registered `wheel_direct` and
  is on, pad otherwise.

Why `auto` and not `pad` as the default: binding a wheel is already the
player's opt-in. A game whose mod offers direct steering does so because
the pad path is worse for a wheel. A player who prefers the pad path sets
Pad. Stock runs and pad players are untouched either way, because the mode
means nothing without a bound wheel. This is open question Q1 in tasks.md:
it needs the orchestrator's or the user's nod.

`wheel_read` reports the mode in force (`direct` 0 or 1). It reports
`steer` 0 while the title's port reads neutral: the menu is open, or a mod
capture or pad playback holds the port. That way a direct-mode mod never
steers from a wheel the title cannot see. `angle_deg` is always the
physical angle.

### D6. Force output: the model, the devices, the fallbacks

Three layers. The first and second are pure, so tests run them on every
host.

**`ffb.c`, the model** (pure; no SDL, no clock). Each device that has a
force output has one `struct xbox_ffb_dev`. One tick takes:

- the player's settings (`struct xbox_ffb_cfg`, D3);
- the requests per source:
  - `mod`: the latest `ffb_set` frame and its time, plus the jolts;
  - `pad`: the rumble the title asked for this player's port;
  - `test`: the menu's test pulse;
  - `base`: the centring spring;
- the mute reasons (D7);
- the wheel's position and velocity: angle and steer, from the raw
  steering axis through D2;
- the device's capabilities;
- `now`.

From these it computes the **desired output** in device-neutral units
(`struct xbox_ffb_out`):

- `constant`, -1..1, right positive;
- `spring_k` 0..1, `spring_c` -1..1;
- `damper_b` 0..1;
- `vib_mag` 0..1, `vib_hz`;
- `lr_low`, `lr_high` 0..1;
- `rumble_low`, `rumble_high` 0..1, for `SDL_RumbleJoystick`.

These are then mapped onto **what the device has**:

| Want | Device has | Sent as |
|---|---|---|
| directional force | `CONSTANT` | the constant effect, `SDL_HAPTIC_STEERING_AXIS` |
| directional force | no `CONSTANT` | dropped (no other effect can pull one way) |
| spring | `SPRING` | the condition effect on the raw axis: `center` = `c` taken back to the axis (`xbox_JoySteerToAxis`: the lock over the rotation, the dead zone, the bind's centre and invert undone), `right/left_coeff = k * g * 32767` with `g = (wheel_degrees / 2) / (lock / 2 - dead zone)`, the steer units per axis fraction; saturation 0xFFFF |
| spring | no `SPRING`, has `CONSTANT` | emulated: `constant += -k_e * (steer - c)` |
| damper | `DAMPER` | the condition effect, `coeff = b * g * 32767` (`g` as for the spring) |
| damper | no `DAMPER`, has `CONSTANT` | emulated: `constant += -b_e * vel_norm` |
| vibration | `LEFTRIGHT` | `large = lr_low`, `small = lr_high` |
| vibration | `SINE` | one sine at the stronger motor's period (D8), `magnitude = vib_mag` |
| vibration | `CONSTANT` only | emulated: a ±mag square at `vib_hz` added to the constant, at most 25 Hz (the 100 Hz tick's limit) |
| vibration | no haptic, joystick rumble cap | `SDL_RumbleJoystick(low, high, 250 ms)`, renewed while held |
| any | nothing | the device has no force output; the rows are hidden (D4) |

Emulation details:

- **The emulated spring and damper** use the wheel's own axis, read at
  each tick. `vel_norm` is the steer per second divided by 10, smoothed
  over 3 ticks.
- **Stability caps.** At 100 Hz with USB latency a stiff emulated spring
  oscillates, so emulated coefficients are capped: `k_e <= 0.6`,
  `b_e <= 0.5`. `tests/input_ffb` checks the caps in closed loop with the
  virtual wheel's physics (D11.1): no growing oscillation from a 90°
  release.
- **The sum.** `constant` is the sum of the mod's constant, the emulated
  terms, the jolts and the test pulse. It is clamped to ±1, then
  multiplied by `ffb_strength`. Hardware spring and damper coefficients
  are scaled by `ffb_strength` too.
- **Gain is applied in software.** `SDL_SetHapticGain(100)` is set once
  when `SDL_HAPTIC_GAIN` exists, so the recording device and the real one
  see the same numbers.
- **Direction.** `ffb_invert` negates the constant as it leaves the
  model, emulated terms included. It does not move a hardware spring's
  centre: that is a place on the axis, the same whichever way the motor's
  sign runs (review of 2026-12-08; it was negated before, which mirrored
  the centre on a wheel that needs Invert).
- **The runaway guard.** On a constant-only wheel the emulated spring and
  damper ride on the constant's sign, which is unverified per driver
  (D8's direction note). With it wrong they push the rim to the lock and
  damp negatively. A rim that speeds away from the spring's centre while
  the commanded constant pulls the other way for
  `XBOX_FFB_RUNAWAY_TICKS` = 15 ticks (150 ms) and reaches
  `XBOX_FFB_RUNAWAY_STEER` = 0.95 of the lock ran away: a correct wheel
  only accelerates with the command when let go, and a hand cranking
  against the spring decelerates before the lock. The emulated spring
  and damper are then held off for that device, an `[FFB]` line says
  why, and the Wheel page shows a `Check` line, until `ffb_invert`
  changes. Hardware conditions need no guard. The two thresholds are
  constants for the tester to check on a DFGT.

**`struct xbox_ffb_ops`, the device** (`ffb.h`):

    struct xbox_ffb_ops {
        uint32_t (*caps)(void *dev);                    /* XBOX_FFB_HW_* */
        int  (*create)(void *dev, int kind);            /* at open: 0, or -1 */
        int  (*update)(void *dev, int kind, const struct xbox_ffb_effect *e);
        int  (*run)(void *dev, int kind);
        int  (*stop_all)(void *dev);
        int  (*rumble)(void *dev, float low, float high, uint32_t ms);
        int  (*autocentre)(void *dev, int percent);
        void (*close)(void *dev);
    };

There are two implementations:

- `ffb_sdl.c`: SDL haptics and `SDL_RumbleJoystick`; SDL hosts.
- `ffb_rec.c`: the recording device (D11.2); every host, pure C and stdio.

The model calls the ops through `xbox_FfbApply(dev, out)`, which holds the
diffing (D8).

### D7. Safety: when forces stop

Every reason is a bit in the model's mute mask. While any bit is set, the
`mod`, `pad` and `base` sources contribute 0. The effects are **updated to
0, not stopped or destroyed**, so they come back without a create.
`test` is muted by every reason except `MENU`, because the tests run from
the menu.

| Reason | Set by | Cleared by |
|---|---|---|
| `MENU` | `enhance_menu_open` → `xbox_FfbMute(XBOX_FFB_MUTE_MENU, 1)` | menu close |
| `FOCUS` | `SDL_EVENT_WINDOW_FOCUS_LOST`, from an event watch in `ffb_sdl.c` (as `keyboard_sdl.c` watches it) | `FOCUS_GAINED` |
| `SUSPEND` | `xbox_HostLifecycleHook` (iOS and Android background; never called on desktops) | resume |
| `STALE` | the model: a claiming mod (D10) gave no `ffb_set` for `XBOX_FFB_STALE_MS` = 200 ms. Its forces fade to 0 over 250 ms. A frozen guest or a stuck `on_frame` stops calling, and this catches it. The title's own pad rumble (no claim) has no such timeout: a title sets its motors once and they run until it sets them again, as a pad's do, so no timeout can tell a hung guest from a long rumble, and a pad would keep shaking too | the next `ffb_set` |
| `OFF` | `input.ffb = false`, or the device's `ffb = false`, for a device already attached when the key changed. Off opens no force device: the attach is skipped (`xbox_JoyFfbWanted`), and turning it off at runtime detaches at the next scan with the autocentre given back, so the wheel keeps its firmware centring rather than a haptic held at autocentre 0 and muted, which would leave it limp | the key |

- **Why mute on the menu.** The guest keeps running behind the menu
  (`enhance_menu.h`), and the title reads a neutral pad, so the car drifts.
  The game's forces would fight a player who has let go of the wheel to use
  the keyboard.
- **Why focus loss mutes on every desktop.** A wheel pulling while the
  player is in another window is never wanted.
- **Hard stops.** Effects are stopped and destroyed and the haptic closed:
  - **Exit**: `xbox_InputShutdown` (already called at exit) and
    `recomp_exit_hook_add` call `xbox_FfbShutdown`. That stops every
    effect, sets the hardware autocentre to the device's `ffb_centring`
    (so the wheel is neither limp nor heavy after the game), and closes
    the haptic.
  - **Unplug**: `joy_close` closes the haptic first (SDL requires the
    haptic closed before its joystick). There is nothing left to stop.
  - **Every other close** of a wheel still plugged in (forces off, the
    Wheel page's listen over, unbound, a new player) stops the effects
    and gives the autocentre back at `ffb_centring`, as at exit
    (`xbox_FfbClose(h, restore)`).
  - **Exit with a dead force thread** (Windows, where exit may kill it
    mid-tick): the stop only tries the locks, and a table that stays
    locked is left to the OS, which releases the device at process exit,
    rather than an exit that hangs.
  - **A crash**: nothing in-process is safe in a signal handler. Linux's
    evdev erases a file's effects when the file is released, and macOS
    releases the IOKit device at process exit. Recorded as a risk.
- **Autocentre.** At open, `SDL_SetHapticAutocenter(0)` when
  `SDL_HAPTIC_AUTOCENTER` exists. The toolkit's `base` spring at
  `ffb_centring` replaces it, so the centring is under the player's
  control and muted with everything else. On a device with no spring and
  no constant, the hardware autocentre is left as it was.

### D8. Update rate, effect reuse and the force thread

- **One force thread** (`ffb_sdl.c`, `pthread`, named `ffb`). It ticks
  every 10 ms (100 Hz) while at least one device has a force output. It
  starts at the first such open and exits at the last close, so a run with
  no wheel never has it.
- **Why a thread of its own:**
  - The window loop's rate follows the present, 30 Hz in some games.
  - The poll thread runs only while the title polls.
  - The emulated spring needs a steady tick.
  - It must keep ticking, and so keep muting, when the guest hangs.
- **Locks:**
  - The model's inputs (mod frames, pad rumble, mutes, tests) are written
    by other threads under `g_ffb_in` (a mutex, held for a copy only),
    never with SDL calls.
  - Each tick copies them, then takes `g_ffb_dev` to read the steering
    axis (`SDL_GetJoystickAxis`, which takes SDL's own joystick lock) and
    apply.
  - Opening and closing the haptic run on the pumping thread under
    `g_slot_lock` and then `g_ffb_dev`. The order is always slot → ffb.
    The force thread never takes `g_slot_lock`, so a rescan never waits
    on a USB write while holding the pads' lock longer than one tick.
- **Effect reuse.** At open, the model creates one effect per kind the
  device supports and the model may use (constant, spring, damper, and one
  of left/right or sine), each `SDL_HAPTIC_INFINITY` long. Each is run
  once at level 0. After that it is only updated. `tests/input_ffb` checks
  this through the recording device: no `create` after open, whatever the
  inputs, over 10 000 ticks.
- **Diffing.** An effect is updated only when its parameters move by more
  than a step:
  - 1/512 of full scale for the constant force (the DFGT's 8-bit force
    resolution is coarser);
  - 1/256 for the coefficients, magnitudes and centre;
  - any change of period.

  So the cap is 100 updates a second per effect, and a steady force sends
  none. `SDL_RumbleJoystick` goes through the existing `xbox_rumble_gate`
  rules (a 250 ms duration, renewed).
- **Periods for vibration.** Pad rumble's low motor means a heavy, slow
  shake: 12 Hz (period 83 ms). The high motor means a light buzz: 40 Hz
  (period 25 ms). With one sine, the stronger of `low` and `0.6 * high`
  picks the period, and the magnitude is that value. A mod's `vib_hz`
  overrides it (D10).

### D9. Mod API v17: steering

    /* ---- version 17 (check size before using these) -------------------
     * Wheels (cat openspec change wheel-page-ffb). player is 0..3, the pad
     * slot a bound wheel feeds ([input.joy.<key>] player - 1). */

    struct xbox_wheel_state {
        uint32_t size;          /* the caller's sizeof; filled up to it */
        int32_t  present;       /* a bound wheel feeds this player */
        int32_t  direct;        /* steering mode in force is direct (D5) */
        float    angle_deg;     /* physical angle from the centre, right +;
                                   always the wheel's own */
        float    steer;         /* -1..1: angle over half the steering lock,
                                   after the dead zone; 0 while the title's
                                   port reads neutral (menu, capture,
                                   playback) */
        float    lock_deg;      /* the steering lock, lock to lock */
        float    wheel_deg;     /* the wheel's rotation, lock to lock */
        float    rate_dps;      /* angular speed, degrees a second, smoothed */
        uint32_t ffb;           /* XBOX_FFB_CAN_*: what forces reach the hands
                                   now (0 when muted, off or none) */
        uint32_t seq;           /* moves with each new reading */
    };
    #define XBOX_FFB_CAN_FORCE   0x1u   /* a directional pull (constant) */
    #define XBOX_FFB_CAN_SPRING  0x2u   /* hardware or emulated */
    #define XBOX_FFB_CAN_DAMPER  0x4u
    #define XBOX_FFB_CAN_VIBRATE 0x8u

    /* Init only: m steers the game from wheel_read when the mode is
     * direct, and the Wheel page offers Pad / Direct. 0, or -1 (not in
     * init, unknown mod). One registration covers every player. */
    int (*wheel_direct)(const struct xbox_mod *m);
    /* Any thread. 0 with *out filled, or -1 for a player out of range or
     * a size under the v17 struct's. With no wheel on player, 0 with
     * present = 0 and the rest 0. */
    int (*wheel_read)(uint32_t player, struct xbox_wheel_state *out);

- **Where the numbers come from.** `wheel_read` reads a per-player
  snapshot, published by `xbox_JoyFeed` on the poll thread at each probe
  (a sequence lock, as `g_raw` is published). So a mod's steering hook,
  which runs on the guest thread after the title's pad read, sees the same
  reading the title just got. `rate_dps` is the difference of two readings
  over the poll clock, smoothed over 50 ms.
- **What the mod must do.** In direct mode, when `steer` is to take effect,
  the mod writes it in place of the stick-derived steering. Where a race
  wants a ratio, it uses `angle_deg` with its own ratio. AM's
  `steering_func` hook (`pre_steering`, `steer_input`) is the place.
  Outside a race the mod does nothing, and the stick path works.
- **A hidden mod** (`XBOX_MOD_HIDDEN`) may call `wheel_direct`. The player
  still controls the mode on the Wheel page, which is not the mod's page.

### D10. Mod API v17: forces

    struct xbox_ffb_frame {
        uint32_t size;          /* the caller's sizeof */
        float    force;         /* -1..1 of the device's maximum torque,
                                   + turns the rim clockwise (to the right);
                                   self-aligning torque is usually -k*slip */
        float    spring;        /* 0..1 stiffness toward spring_centre */
        float    spring_centre; /* -1..1, in steer units (D2) */
        float    damper;        /* 0..1 */
        float    vibrate;       /* 0..1: road texture, kerbs, engine */
        float    vibrate_hz;    /* 0: the default, 12 Hz */
        uint32_t flags;         /* XBOX_FFB_PASS_PAD_RUMBLE */
    };
    #define XBOX_FFB_PASS_PAD_RUMBLE 0x1u /* the title's pad rumble reaches
                                             the wheel too (Rumble row) */

    /* Init only: m drives the forces of every player's wheel. From then
     * on the pad rumble reaches a wheel only through frames flagged
     * XBOX_FFB_PASS_PAD_RUMBLE, and the base centring spring applies only
     * while m's frames are stale (D7). 0, or -1 (not in init, unknown
     * mod, or another mod claimed first: one driver). */
    int (*ffb_claim)(const struct xbox_mod *m);
    /* Any thread, once per guest frame (on_frame or a hook). The frame is
     * copied; fields are clamped to their ranges; the player's Strength,
     * Spring, Damper and Rumble rows scale it. 0, or -1 (no claim, player
     * out of range, size under v17's). With no wheel on player, 0 and
     * nothing happens, so a mod need not check. */
    int (*ffb_set)(uint32_t player, const struct xbox_ffb_frame *f);
    /* Any thread: a one-shot pull on top of the frame, force -1..1 decaying
     * linearly to 0 over ms (20..1000): a collision, a kerb strike, a
     * landing. Up to 4 overlap; the oldest is dropped. 0, or -1 as
     * ffb_set. */
    int (*ffb_jolt)(uint32_t player, float force, uint32_t ms);

- **The units are the device's maximum**, not newtons. Wheels range from
  about 2 Nm (DFGT) to 20 Nm and more (direct drive). A mod that knows the
  car's torque normalises it to its own sense of full, and the player's
  Strength sets how much of the wheel that is.
- **One driver.** Two mods summing forces would make the strength
  meaningless. `ffb_claim` refuses a second claimant.
- **The stale watchdog** (D7) means a mod never has to "turn forces off".
  It stops calling, for example in the game's pause screen, and they fade
  out. To show a paused car, it sends `force = 0` with a gentle spring.
- **With no claiming mod** (every game today): `pad` (the title's rumble
  to the wheel, scaled by Rumble) plus `base` (the centring spring). This
  is the tracker item's "default: Xbox pad rumble mapped to wheel rumble".
- **Pad rumble to a wheel.** `xbox_InputSetState(port)` also hands the
  levels to `xbox_FfbPadRumble(port, low, high)` for each force device
  feeding that port. Today a slot fed only by a wheel answers
  `ERROR_DEVICE_NOT_CONNECTED` from `set_state`, because no pad is there.
  It now answers `ERROR_SUCCESS` when a force device took the levels, as a
  connected port must.

### D11. Verification without a wheel

#### D11.1 The virtual wheel (`RECOMP_JOY_VIRTUAL`)

A debug row, `joy_virtual` (alias `RECOMP_JOY_VIRTUAL`). It takes
`=dfgt`, `=g29`, or `=@<script>`. At SDL start it attaches an SDL virtual
joystick:

- `SDL_AttachVirtualJoystick` with `type = SDL_JOYSTICK_TYPE_WHEEL`;
- the vendor, product, name and axis, button and hat counts of the model
  it imitates. The DFGT is `046d:c29a`: axis 0 steering (14-bit range,
  scaled to SDL's), axis 1 throttle and axis 2 brake (separate axes in
  native mode, resting at +32767), 25 buttons and 1 hat;
- a `Rumble` callback, so the `SDL_RumbleJoystick` path is exercised too.

It is driven on the pumping thread. That is the same pipeline a USB wheel
takes, from the listing on: the key, `xbox_JoyWanted`, opening, the merge,
the Wheel page, capture.

A virtual joystick has no SDL haptic. So when `joy_virtual` is set and
`ffb_fake` is not, `ffb_fake` defaults to
`<user dir>/logs/ffb-<time>.csv`, and the virtual wheel always gets the
recording device (D11.2).

**Bindings.** When no file has a table for the virtual wheel's key, the
model's preset applies in memory and is never saved: `axis0` → `left_x`,
`axis1` → `right_trigger` (pedal, invert), `axis2` → `left_trigger`
(pedal, invert), and the face buttons to A, B, X, Y. A run then needs no
config. A file's table wins, so capture can be tested too.

**The script**, pure (`joy_vwheel.c`), one step a line:

    # comments
    device 046d:c29a "Driving Force GT" degrees=900   # optional; =dfgt's values
    0:steer=0                     # degrees, right +; hands on the wheel
    500:steer=-90~400             # ramp to -90 over 400 ms
    g120:throttle=1~200           # g<poll>: by the title's port-0 polls
    g300:button0=1  g304:button0=0
    g400:hat0=up
    3000:hands=off                # let go: the forces turn the wheel
    6000:hands=on
    9000:@end                     # with RECOMP_DEBUG=pad_quit, ends the run

- The clocks are those of the pad script (`pad_script.h`): wall ms from the
  title's first pad read, or `g<poll>`. One clock per script. There is no
  flip clock: the input library does not see flips.
- **Hands on**: the angle follows the script's target through a stiff
  virtual hand (`k_hand`), so steps and ramps land where they are written.
- **Hands off**: the angle integrates
  `J * θ'' = T_max * τ(θ, θ') - b * θ'`, clamped at ±degrees/2, where:
  - `τ` is the torque the recording device says the hardware would make:
    the constant, plus the device-side spring and damper when the fake
    caps include them (the fake simulates the condition effects as a
    wheel's firmware would);
  - `J`, `b` and `T_max` default to DFGT-class values (`physics
    inertia=0.02 friction=0.05 torque=2.0`, in SI units, overridable by a
    `physics` line).

  This closes the loop: a centring spring returns a released wheel to
  centre, a self-aligning torque pulls it straight, and a too-stiff
  emulated spring oscillates.
- `tests/input_ffb` runs the script and physics pure, with a fake clock.
  `tests/input_joy_sdl` runs them through SDL.

#### D11.2 The recording force device (`RECOMP_FFB_FAKE`)

A debug row, `ffb_fake` (alias `RECOMP_FFB_FAKE`):

    =<path.csv>[;caps=constant+spring+damper+sine+leftright+rumble][;phantom]

Every device that opens with a force output gets the recording device
(`ffb_rec.c`) in place of SDL haptics. That includes the virtual wheel and
a real wheel, whose haptic is then left closed. It reports the caps it was
given (default: all) through the same `caps` op, so each fallback row of
D6 can be forced: `caps=constant` is the in-kernel Linux DFGT case,
`caps=rumble` a rumble-only device.

It writes one CSV row per tick per device (10 ms) with these columns:

    t_ms,player,src,mute,req_force,req_spring,req_centre,req_damper,
    req_vib,req_vib_hz,jolt,pad_low,pad_high,out_constant,out_spring_k,
    out_spring_c,out_damper,out_vib_mag,out_vib_hz,out_lr_low,out_lr_high,
    out_rumble_low,out_rumble_high,angle_deg,steer,rate_dps,ops

- `src` is the sources that contributed (`m`, `p`, `b`, `t`).
- `mute` is the mask, in hex.
- `ops` lists the operations of that tick (`create:constant;run:constant;
  update:spring`), so tests and readers count creates and updates without
  a second file.
- The file is buffered, flushed every second and at close, and capped at
  64 MB with one `[FFB]` line. That is about 3 hours at 100 Hz.
- `scripts/ffb_csv.py` in cat (stdlib only) summarises a file: the force
  histogram, the update rate per effect, the mute spans. Optionally it
  plots to PNG when matplotlib is present. The plot is for a human, never
  for a gate.

**Phantom** (`;phantom`): when no bound wheel is open, it creates one
force device on player 1 that reads its angle from the title's left stick
X: `angle = lx / 32767 * 450` degrees, as a 900-degree wheel. This is for
hosts with no SDL joysticks (Windows until the tracker item) and for scripted laps
with `RECOMP_PAD_SCRIPT`. A game's force mod then runs and records on the
Windows PC, from the telemetry harness's pad files, with no wheel
and no SDL. `wheel_read` reports `present = 1` with the phantom's angle,
so direct steering can be exercised the same way.

#### D11.3 The force scope

- **The model's ring.** The model keeps the last 4 s of each device's
  output: 400 ticks of `out_constant` (after the strength), the steering
  angle, and the vibration magnitude. It is one writer (the force thread)
  and lock-free readers (a sequence counter).
- **In the menu**, the Wheel page draws the ring in the layout's `extra`
  block (`MENU_U_GRAPH` tall):
  - the force as a filled trace around a centre line (right up);
  - the angle as a thin line on the same time axis, scaled to the lock;
  - vibration as a band under the axis;
  - the mute spans shaded.

  While the menu is open the game's forces are muted (D7). The scope then
  shows the 4 s before the menu opened, frozen and labelled "before the
  menu". A test pull redraws it live.
- **In game**, `overlay.ffb_scope = true` draws the same trace, smaller, in
  a strip at the screen's bottom-left: overlay layer `NV2A_OVL_FFB`, beside
  `NV2A_OVL_PADREC`. With it on, someone watching a scripted lap on video
  can judge whether the forces follow the car. It is off by default and
  never on in goldens (`RECOMP_HOST_PAD=0` leaves nothing to draw, and
  `RECOMP_CONFIG=none` keeps the key off).

#### D11.4 What only a real wheel can check

These are owed to a tester. The user has no wheel. The Reddit DFGT owner
may test a release, and the checklist goes in the release notes for them:

- the sign of the steering-axis force on Logitech (the test pulls), and
  whether `ffb_invert` is ever needed;
- the felt strength and the default 75;
- whether the emulated spring and damper feel smooth at 100 Hz over USB
  with the in-kernel driver;
- the autocentre left behind after exit;
- the macOS ForceFeedback plugin path (G HUB) on a supported wheel.

The no-wheel checks cover the pipeline, the numbers, the safety stops and
the closed-loop stability, not the feel.

### D12. Platforms

| Host | Wheels | Forces |
|---|---|---|
| Linux, Deck (native) | SDL joysticks | evdev FF through SDL. The in-kernel `hid-lg4ff` gives the DFGT constant force and autocentre only, so spring and damper are emulated (D6). `new-lg4ff` adds hardware conditions. Writing FF needs write access to the event node, which the seat's uaccess rules give a logged-in user |
| macOS | SDL joysticks (a DFGT may come up in compatibility mode, `c294`, 270°) | IOKit ForceFeedback through SDL. Needs the maker's plugin (G HUB on supported wheels). Without one, `SDL_IsJoystickHaptic` is false and the page says "no force feedback driver" |
| Android | SDL joysticks over USB OTG | at most `SDL_RumbleJoystick` |
| iOS | none (as in `input-wheel`) | none |
| Windows | none until the tracker item. XInput wheels are pads | the pad's own XInput rumble, unchanged. The phantom recording device (D11.2) works |

When the tracker item brings SDL3 joysticks to Windows, `ffb_sdl.c` compiles there
unchanged. DirectInput force feedback through SDL's Windows haptic driver
needs exclusive foreground access, which SDL handles. That is the tracker item's
check, not this change's.

### D13. Environment keys and traces

- `RECOMP_INPUT_FFB` (CONFIG, enhancements layer): `input.ffb`, 1/0,
  default 1. It gets a `recomp_env.h` row and a cat `docs/env.md` row.
- `joy_virtual` (DEBUG, alias `RECOMP_JOY_VIRTUAL`): `=dfgt|=g29|=@<script>`
  (D11.1).
- `ffb_fake` (DEBUG, alias `RECOMP_FFB_FAKE`):
  `=<csv>[;caps=...][;phantom]` (D11.2). It uses `;` because the debug
  table splits flags on commas.
- Trace flag `ffb`. `[FFB]` lines report:
  - each device's force output at open (the caps, which effects were
    created, what is emulated);
  - claims and `wheel_direct` registrations;
  - each mute change;
  - stale fades;
  - once a second while forces run, the peak force, the updates per
    effect and the mute mask.
- `input.steer_lock` and `overlay.ffb_scope` are config only, with no env
  row. The per-device keys have none either, like `[input.pad]`.

### D14. Tests

- **`tests/input_ffb`** (pure, every host, no SDL):
  - the D6 table, row by row, through the recording ops with forced caps;
  - the clamps and the strength scaling;
  - invert;
  - D7: each mute reason zeroes the output within one tick and leaves
    effects created, `test` survives `MENU`, the stale fade timing, the
    jolts' decay and their 4-slot cap;
  - D8: no create after open in 10 000 random ticks, no update for a
    steady input, at most one update per effect per tick, the deadbands,
    the vibration periods;
  - the pad-rumble default, and that it is suppressed by a claim unless
    the frame flags `PASS_PAD_RUMBLE`;
  - the CSV columns and the `ops` field;
  - the virtual wheel's script parse (each step kind, ramps, both clocks,
    errors with line numbers) and its physics in closed loop:
    - a released wheel at 90° with centring 30 returns within 1° in under
      2 s, without growing oscillation;
    - an emulated spring at its cap does not grow over 10 s;
    - `caps=constant` versus `caps=constant+spring` differ only within a
      tolerance;
  - the scope ring.
- **`tests/input_joy`**:
  - `axisN_centre` maths, with each side's travel and the exact ends;
  - D2's angle, steer and lock conversions;
  - `input.steer_lock` as the range when none is set;
  - the degrees table;
  - the qualifying-wheel rule (D1);
  - the pedal calibration detector on scripted frames;
  - the `wheel_read` snapshot (steer 0 while the port is neutral).
- **`tests/enhance_joy`**: the new keys' layering, clamps and lines;
  `input.ffb`.
- **`tests/input_joy_sdl`**:
  - the `=dfgt` virtual wheel is listed with its key and type, binds by
    its preset, and steers slot 0;
  - pad rumble asked on slot 0 reaches its `Rumble` callback through
    `SDL_RumbleJoystick` (with `ffb_fake` off and haptics absent);
  - with `ffb_fake`, the CSV gets rows and stops (mute `OFF`) on detach;
  - `RECOMP_HOST_PAD=0` and `input.ffb=false` open no force device and
    start no thread.
- **`tests/enhance_menu`**:
  - `PAGE_WHEEL` is hidden with no qualifying device and shown with one;
  - the rows per caps (none, rumble only, full);
  - `Steering mode` only after `wheel_direct`;
  - `Set centre` and `Calibrate pedals` write the expected keys from fake
    frames;
  - the Controls device page hides the handed-over tuning rows for a wheel
    and keeps them for a flight stick.
- **`tests/enhance_mod`**:
  - the v17 entries: `wheel_direct` and `ffb_claim` only in init, a second
    claim refused, `ffb_set` without a claim refused, size checks;
  - `wheel_read` with no wheel (`present = 0`);
  - a hidden mod may claim.

  The three tests that pin the version move to 17: `input_actions`,
  `mod_guest_call`, `mod_status`.

## Risks

- **The force's sign on real hardware.** SDL's steering-axis direction
  through evdev and IOKit has not been checked on a Logitech wheel by
  anyone here. Mitigated by the test pulls and `ffb_invert`. The tester
  checks it first.
- **An emulated spring on a slow USB path can buzz.** The caps on emulated
  coefficients are checked in closed loop on the virtual physics, but real
  latency differs. The tester's feel check may lower the caps. They are
  constants in `ffb.c`, not keys.
- **A crash leaves the last force.** This relies on the OS releasing the
  device (D7). A crash mid-corner on Linux erases the effects with the fd.
  On macOS it is untested.
- **macOS has no driver for older Logitech wheels.** The DFGT shows rumble
  or nothing. It is documented on the page, which says why.
- **The force thread uses power on the Deck.** It runs only while a
  device with a force output is open, and a steady force sends nothing.
- **Mod API growth.** Five entries, and two structs with their own `size`
  fields, so both can grow.

Branches:

- toolkit `input/wheel-ffb` off `posix-host/portability` `38d5f8fa`, in
  `wt/wheel-ffb/xboxrecomp`;
- cat `wheel-ffb/spec` off `main` `c34d71ca`, in `wt/wheel-ffb/cat` (this
  spec, then the `docs/env.md` rows and `scripts/ffb_csv.py`);
- Auto Modellista `wheel/am` off AM `main` `239fc77`, in `wt/wheel-ffb/am`
  (against D9 and D10).
