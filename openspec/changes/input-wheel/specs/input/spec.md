## ADDED Requirements

### Requirement: Joysticks that are not gamepads are an input source
The toolkit SHALL list the host joysticks that are not gamepads (on SDL hosts, `SDL_IsGamepad` false; on Windows, DirectInput game controllers that are not XInput devices) and SHALL open only those with a binding in `[input.joy.<device>]`, or all of them while the menu's device page is shown. A bound device SHALL feed the slot of its `player` (default 1, slot 0). It SHALL merge onto that slot's mapped pad axis by axis (the larger magnitude wins), with buttons ORed and analog controls maxed, before tilt. A slot with no pad SHALL read connected while a bound device feeds it. Every change to the merged output SHALL move the packet number. Gamepads SHALL keep their slots and their reads, unless the player sets `as = "joystick"` for a device. `input.joysticks = false` and `RECOMP_HOST_PAD=0` SHALL keep every joystick out.

#### Scenario: An unbound wheel changes nothing
- **WHEN** a wheel is attached and no file has an `[input.joy.*]` key
- **THEN** it is listed but not opened, and every slot's mask and state reads bit for bit as without it

#### Scenario: A bound wheel steers player 1
- **WHEN** `[input.joy.046d_c24f]` binds `axis0 = "left_x"` and the wheel turns to +16384
- **THEN** slot 0's left stick X reads about +16384, the slot reads connected with no pad attached, and the packet number moves

#### Scenario: A pad and a wheel together
- **WHEN** a gamepad sits on slot 0 and a wheel bound to `left_x` and `right_trigger` feeds player 1
- **THEN** the pad keeps slot 0, its buttons and its left stick Y pass through, and the wheel's steering and throttle merge in

#### Scenario: Goldens stay isolated
- **WHEN** a golden runs with `RECOMP_HOST_PAD=0` and a wheel plugged into the host
- **THEN** no joystick is listed or opened, and the frames match the references

### Requirement: Joystick bindings are per device and layered
`[input.joy.<key>]` SHALL be keyed by the USB vendor and product in lower-case hex (`046d_c24f`), or by `guid_` and the SDL GUID when the host gives neither. A source key (`axisN`, `buttonN`, `hatN_up|down|left|right`) SHALL name a Duke control, a stick axis or a stick half, or `none`. An axis source SHALL take `_mode` (`full`, `pedal`, `upper`, `lower`), `_range`, `_dead_zone`, `_min` and `_invert`. A source SHALL be decided whole by the highest file (title, user, defaults) that names it. Errors SHALL be `[INPUT]` lines that leave the rest applied.

#### Scenario: The user file unbinds a default
- **WHEN** the defaults file binds `axis3 = "left_trigger"` and the user file sets `axis3 = "none"`
- **THEN** axis 3 drives nothing, and the defaults' `axis3_mode` is not applied

#### Scenario: A setting without its source
- **WHEN** a file sets `axis2_invert = true` and no `axis2`
- **THEN** an `[INPUT] config error` line names it, and the other keys apply

### Requirement: The axis maths
An axis SHALL map to a unit input by its mode (signed for `full`, rest-to-pressed for `pedal`, one half for `upper` and `lower`), after invert. Then, with dead zone d, range r and minimum m, the output SHALL be 0 for an input at or under d, and otherwise `m + (1 - m) * min(1, (t - d) / (r - d))`. It SHALL be written as a stick value (±32767), a stick half, an analog value (0 to 255) or a digital press at `input.pad_threshold`. Full input SHALL give full output, and -32768 SHALL NOT overflow.

#### Scenario: Range saturates a wheel
- **WHEN** `axis0_range = 0.5` and the wheel turns to half of its travel to the right
- **THEN** the stick reads +32767

#### Scenario: A pedal that rests high
- **WHEN** `axis2_mode = "pedal"`, `axis2_invert = true`, and the pedal moves from +32767 (rest) to -32768 (pressed)
- **THEN** `right_trigger` goes from 0 to 255

### Requirement: The menu binds joysticks by capture
The Controls page SHALL list the joysticks under "Wheels and joysticks", and give each device a page with its player, a row per Duke target, and, for a bound axis, its mode, range, dead zone, minimum, invert and a live in/out readout. A on a target row SHALL capture the next joystick input: a button or a hat direction at once, an axis once it moves a quarter of its travel from its rest at arm and is held 400 ms or let go. The capture SHALL infer the mode and invert from the rest and the direction asked. Esc, B on a pad, or 10 s SHALL cancel. Changes SHALL apply at once and be saved by Save as differences.

#### Scenario: Turn the wheel to bind steering
- **WHEN** the player captures Left stick X and turns a centred wheel to the left
- **THEN** the axis binds to `left_x` in `full` mode with `invert = true`

#### Scenario: Press the pedal to bind throttle
- **WHEN** the player captures Right trigger and presses a pedal resting at +32767
- **THEN** the axis binds to `right_trigger` in `pedal` mode with `invert = true`

### Requirement: Windows reads wheels through DirectInput on demand
The Windows build SHALL load `dinput8.dll` only once a joystick binding exists or the menu's "Look for wheels" runs, and SHALL NOT import it. It SHALL enumerate off the poll and window threads, skip XInput devices, and key devices by `DIPROP_VIDPID` like the SDL hosts.

#### Scenario: Stock Windows run
- **WHEN** the Windows exe runs with no `[input.joy.*]` key
- **THEN** `dinput8.dll` is never loaded, and XInput reads are as before
