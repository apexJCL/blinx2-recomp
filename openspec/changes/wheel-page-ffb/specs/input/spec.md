## ADDED Requirements

### Requirement: A Wheel page for wheel players
The menu SHALL show a Wheel section when a listed or bound joystick qualifies as a wheel: SDL types it a wheel, or its config binds a `full`-mode axis to `left_x` or `right_x`. It SHALL be hidden otherwise. The page SHALL offer:
- a device picker when two or more devices qualify;
- live steering (degrees and percent), pedals and buttons;
- capture shortcuts for steering, throttle and brake;
- the wheel's rotation and the steering lock in degrees, `Set centre`, the steering dead zone, and pedal calibration;
- the steering mode, offered only when a game mod registered direct steering;
- the force feedback rows (strength, centring spring, spring, damper, rumble, direction, scope, test pulls), hidden when the device has no force output.

The steering lock SHALL be stored as the steering axis's existing `axisN_range` (`lock = range * wheel_degrees`). Settings SHALL be saved per device in `[input.joy.<key>]`. For a qualifying device, the Controls device page SHALL hand the steering and pedal tuning rows to the Wheel page. It SHALL keep every other axis's rows and every non-wheel device's rows.

#### Scenario: A pad player never sees it
- **WHEN** only gamepads are connected and no file has an `[input.joy.*]` table
- **THEN** the rail has no Wheel section

#### Scenario: Steering lock in degrees
- **WHEN** a 900-degree wheel's steering lock is set to 270 on the Wheel page
- **THEN** the steering axis's `axisN_range` reads 0.3, and turning the wheel 135 degrees right gives full right stick

#### Scenario: Set centre
- **WHEN** the wheel rests at raw +600 and the player presses A on `Set centre`
- **THEN** `axisN_centre = 600` is in force, the steering reads 0 degrees there, and full lock on each side still reads ±1

#### Scenario: No force feedback driver
- **WHEN** the device has no SDL haptic and no rumble capability, and no recording device is set
- **THEN** the force feedback rows are hidden and one row says force feedback is not available and why

### Requirement: Force feedback reaches a bound wheel
For each bound device that has a force output and `input.ffb` and its `ffb` key on, the toolkit SHALL drive force feedback:
- through SDL haptics: constant force on the steering axis, spring, damper, and sine or left/right vibration;
- emulating a missing spring or damper in the constant force, with capped coefficients;
- falling back to `SDL_RumbleJoystick` for vibration.

It SHALL create each effect once when the device opens. It SHALL update an effect only when the change passes a deadband, at most 100 times a second. The player's strength SHALL scale every force. With no game mod driving forces, the title's pad rumble for that player's port SHALL reach the wheel as vibration, scaled by the Rumble setting, with a centring spring at the `ffb_centring` setting in place of the wheel's hardware autocentre. With no bound wheel, no haptic subsystem SHALL be initialised and no force thread SHALL run.

#### Scenario: Pad rumble on a wheel
- **WHEN** a game with no force mod asks port 0 for rumble (low 40000, high 0) and a wheel with a sine effect feeds player 1
- **THEN** the wheel's sine effect is updated to about 61% magnitude times the Rumble setting, at a 12 Hz period, and no effect is created

#### Scenario: Constant force only
- **WHEN** the device reports only constant force (the in-kernel Linux DFGT) and the centring spring is 30
- **THEN** the spring is emulated in the constant force from the wheel's position, and the Wheel page lists the spring as emulated

#### Scenario: Stock runs open nothing
- **WHEN** a run has `RECOMP_HOST_PAD=0`, or no `[input.joy.*]` binding
- **THEN** `SDL_INIT_HAPTIC` is never initialised, no force thread starts, and `xbox_InputSetState` behaves as before

### Requirement: Forces stop whenever the player cannot be driving
The game's forces (from a mod, the pad rumble, and the centring spring) SHALL go to zero within one tick while any of these holds:
- the menu is open (the menu's own test pulls excepted);
- the window has lost focus;
- the app is suspended;
- `input.ffb` or the device's `ffb` key is off.

A claiming mod that gives no frame for 200 ms SHALL have its forces faded to zero within a further 250 ms. On exit the toolkit SHALL stop and destroy every effect, set the hardware autocentre to the player's centring setting, and close the haptic. On unplug it SHALL close the haptic before the joystick.

#### Scenario: The menu opens mid-corner
- **WHEN** a mod is sending a constant force of 0.6 and the player opens the menu
- **THEN** the next tick sends a constant force of 0, and the effect stays created for when the menu closes

#### Scenario: The guest hangs
- **WHEN** the claiming mod's last `ffb_set` was 200 ms ago
- **THEN** its forces fade to zero over the next 250 ms, whether or not the guest's threads still run

### Requirement: Mods steer from the wheel and drive its forces
Mod API version 17 SHALL add `wheel_direct`, `wheel_read`, `ffb_claim`, `ffb_set` and `ffb_jolt`.
- `wheel_read(player)` SHALL report:
  - whether a bound wheel feeds the player;
  - whether direct steering is in force;
  - the physical angle in degrees (right positive);
  - the steer, -1..1 over half the steering lock, reading 0 while the title's port reads neutral;
  - the lock and the rotation in degrees, the angular rate, and which forces reach the hands.
- `wheel_direct` (init only) SHALL make the Wheel page offer Direct. The default mode `auto` SHALL resolve to direct while such a mod is on.
- `ffb_claim` (init only) SHALL allow one driver per process.
- `ffb_set` SHALL take a per-frame force, spring, spring centre, damper and vibration, clamp them, and scale them by the player's settings.
- `ffb_jolt` SHALL add a decaying pull.

With no wheel, these calls SHALL succeed and do nothing, so a mod needs no check.

#### Scenario: Direct steering
- **WHEN** a mod registered `wheel_direct`, the device's `steer_mode` is `auto`, and the wheel is turned 45 degrees right with a 360-degree lock
- **THEN** `wheel_read(0)` reports `direct = 1`, `angle_deg` 45 and `steer` 0.25, and the stick still reads the pad-mode value

#### Scenario: A second force driver
- **WHEN** a second mod calls `ffb_claim` during its init
- **THEN** the call returns -1 with one `[MOD]` line, and only the first mod's frames drive the wheel

### Requirement: Wheel support is verifiable without a wheel
The toolkit SHALL provide three verification tools:
- **a virtual wheel** (`RECOMP_JOY_VIRTUAL`): an SDL virtual joystick with a real wheel's vendor, product, axes and buttons, driven by a script on a millisecond or poll clock, with a hands-off mode in which the recorded forces turn it;
- **a recording force device** (`RECOMP_FFB_FAKE`): chosen capabilities, every tick's requests, outputs and effect operations written to a CSV, and an optional phantom wheel on player 1 for hosts with no SDL joysticks;
- **a force scope**: on the Wheel page, and in game behind `overlay.ffb_scope`, showing the last 4 seconds of force, angle and vibration.

#### Scenario: A scripted lap with no wheel
- **WHEN** a run sets `RECOMP_JOY_VIRTUAL=dfgt` and `RECOMP_FFB_FAKE=ffb.csv;caps=constant`
- **THEN** the virtual Driving Force GT is listed as `046d_c29a`, steers player 1 by its preset, and `ffb.csv` gets one row per 10 ms tick with the requested and sent forces and the operations of each tick

#### Scenario: Hands off returns to centre
- **WHEN** the virtual wheel is released at 90 degrees with the centring spring at 30 and no game force
- **THEN** it returns to within 1 degree of centre in under 2 seconds, without a growing oscillation

#### Scenario: Windows with no joysticks
- **WHEN** the Windows build runs with `RECOMP_FFB_FAKE=ffb.csv;phantom` and a pad script steering with `lx`
- **THEN** a force mod's `wheel_read(0)` reports a present wheel at the stick's angle, and its `ffb_set` frames are recorded in `ffb.csv`
