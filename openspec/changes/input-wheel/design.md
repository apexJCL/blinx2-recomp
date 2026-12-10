## Context

The input layer (toolkit `src/input`, base `posix-host/portability`
`da782882`) has one host-pad backend per platform, behind
`xbox_input_backend` (`input_backend.h`):

- `xinput_device.c`, `_WIN32`: XInput. `xi_get_raw` reads a user index
  into an `InputRaw` (`xbox_PadRawXInput`). It has no device list.
- `xinput_device.c`, POSIX: SDL3 gamepads. `rescan` (on the thread that
  pumps SDL, under `g_slot_lock`) closes what SDL lost and opens each id
  from `SDL_GetGamepads` into `g_slot[port]` (`open_device`: the port the
  same GUID last held, else the lowest free one). `sdl_get_raw` reads a slot
  under the lock, and `sdl_read_raw` only tries it (the flip tick).
  `device_watch` already raises `g_rescan` on `SDL_EVENT_JOYSTICK_ADDED`
  and `_REMOVED`.

`input_core.c` owns the per-slot connection cache. `probe` reads the
backend, falls back to the touch controls (`touch_read`) when no pad
answers, maps the raw pad (`map_raw`, the `[input.pad]` setup), and on
slot 0 runs the tilt hook (`g_tilt`). The touch source and tilt are the
templates for an extra source: a pure model in `src/input` that tests run
on every host, a host feed, and a hook pointer in `input_core.c` that is
NULL while the feature is off.

Titles read slots in two ways. A title that goes through `xbox_InputGetState`
reads slot N as port N. Cat's `pad_input.c` reads every slot alone
(`xbox_InputGetPadState`) and routes slots to ports itself (`pad_slots`),
and `RECOMP_HOST_PAD=0` keeps it from calling `xbox_InputInit` at all.

Config: `enhance_input.c` reads `[input.pad]` from the three files
(`enhance_cfg_file`: 0 title, 1 user, 2 defaults). The highest file that
names a control decides it. The menu saves through `enhance_cfg_patch`
(differences only). `recomp_cfg` takes dotted tables and bare keys of
`[A-Za-z0-9_-]`, and no inline tables.

The menu's capture (`s_cap`, `capture_step` in `enhance_menu.c`) runs
`CAP_RELEASE`, then `CAP_ARMED`, with a 10 s timeout. Keys bind at once,
and a pad set binds once it has been held 400 ms or released. A mod's
detail page (rows `R_CTL`) is the template for a page per item.

## Goals / Non-Goals

Goals:

- Wheels, pedals, shifters and flight sticks (joysticks that are not
  gamepads) drive the Duke pad of a chosen player, on every host the
  toolkit ships on.
- Bound by capture in the menu, with per-axis mode, range, dead zone,
  minimum output and invert, and saved per device.
- Pads, the goldens and stock runs unchanged.

Non-goals (first version):

- Force feedback (phase 3).
- Wheel buttons as host actions (`[input.actions]`) or menu navigation.
- Response curves beyond linear with a minimum output.
- A shipped preset for any wheel.
- iOS: its GameController framework gives SDL no generic joysticks.
- Several bindings from one source. A source has one target, and a target
  may have several sources.

## Decisions

### D1. What counts as a joystick: SDL's own split

A device is a joystick for this feature when SDL lists it
(`SDL_GetJoysticks`) and `SDL_IsGamepad(id)` is false. Every gamepad stays
on today's path: `rescan`, `open_device`, slot assignment and rumble are
not touched. A wheel that SDL already maps as a gamepad (some have entries
in SDL's database, and an Xbox-mode wheel under `xpad` is one) keeps
working as a pad, with steering on the left stick X, as it does today.

For that case only, `[input.joy.<device>] as = "joystick"` moves the
device across. `open_device` then skips a gamepad whose vendor and product
match, and the joystick side opens it. The pad path changes only for a
device the player named. On Windows an XInput device cannot be moved,
because XInput gives no vendor and product; the menu says so.

Rejected: opening every joystick as a gamepad through a generated mapping
(`SDL_AddGamepadMapping`). A wheel has no shape a Duke mapping fits (900
degrees of steering, pedals that rest at one end of their axis), and that
is exactly why the binding model below exists.

### D2. Discovery, opening, and the threads

Everything lives in the SDL branch of `xinput_device.c`, beside the pads,
because it needs the same lock, the same pumping thread and the same
rescan:

- `struct sdl_joy g_joy[XBOX_JOY_MAX]` (8): the `SDL_Joystick *`, the
  instance id, the device key (D4), the axis, button and hat counts, the
  SDL joystick type, the name, and the rest value of each axis
  (`SDL_GetJoystickAxisInitialState` when it answers, else the first
  read).
- `rescan` gains a second pass over `SDL_GetJoysticks`. It skips gamepads
  (unless `as = "joystick"`), closes joysticks SDL lost, and opens a listed
  joystick when `xbox_JoyWanted(key)` says so. That is true when the
  config has a binding for the key, or while the menu's device page is open
  (`xbox_JoyListen(1)`). An unwanted joystick is listed, by name and key
  only, and never opened, so an unbound wheel costs nothing and its
  reports never wake anything.
- The list (key, name, type, counts, open, which slot it feeds) is
  published for the menu under a spin lock, as `g_raw` is.
- Reads: the poll thread reads an open joystick under `g_slot_lock`, as
  `sdl_get_raw` reads a pad (`SDL_GetJoystickAxis`, `_Button` and `_Hat`
  read SDL's cached state, which the pump updates). The menu's readout and
  capture use a try-lock read, as `sdl_read_raw` does, and keep the last
  snapshot when it is busy.
- Headless (no window pump), the poll thread's `maybe_rescan` covers the
  joysticks too, and `SDL_UpdateJoysticks` replaces nothing:
  `SDL_UpdateGamepads` already updates every joystick.

`SDL_INIT_GAMEPAD` already starts the joystick subsystem, so there is no
new SDL init. `input.joysticks = false` skips the second pass entirely.

New members at the end of `xbox_input_backend`, so positional initializers
and the tests' fake backends keep compiling with NULL:

    int   (*joy_list)(struct xbox_joy_info *out, int max);
    DWORD (*joy_read)(int dev, struct xbox_joy_raw *raw);   /* poll thread */
    DWORD (*joy_peek)(int dev, struct xbox_joy_raw *raw);   /* try-lock: menu */

`struct xbox_joy_raw`: `int16_t axis[16]`, `uint64_t buttons`,
`uint8_t hat[4]` (SDL's hat bits), and the counts. A device with more
axes, buttons or hats has the rest ignored, with one `[INPUT]` line.

### D3. Which slot a device feeds, and the merge

Each device has `player` (1 to 4, default 1), the backend slot it feeds,
which is slot `player - 1`. A title that reads ports straight
(`xbox_InputGetState`) gets that port. Cat's `pad_slots` routes slots
itself, and a slot fed by a joystick reads to it exactly like a pad on
that slot (the touch source sets the precedent). A joystick never takes a
pad slot in `g_slot` and never moves a pad: pads keep the rules of the
"Hot-plugging follows the host" requirement.

In `probe(port)`, after `map_raw` and before the tilt hook, the core calls
`g_joy_hook(port, &st->Gamepad, pad_connected)`. The hook is set only
while at least one device in the config has a binding, so the stock path
pays one load. The hook (in `joy.c`, through the backend's `joy_read`):

- reads every open, bound device whose `player - 1` is `port`;
- maps each one to a partial Duke pad (D5), noting which fields it wrote;
- merges onto the pad. Buttons are ORed. An analog button takes the larger
  value. A **stick axis takes the larger magnitude, axis by axis**, not
  `xbox_InputMap_PadMerge`'s whole-stick rule: a wheel writes only X, and a
  pad stick resting at (0, 1200) must not outvote the steering;
- returns the count of changes to the merged output so far. The core adds
  it to the packet number, as tilt does, because a title reading edges by
  packet would otherwise miss a wheel-only change.

When the backend reports no pad on the slot (and no touch pad), a bound,
open device still makes the slot connected (`rc = ERROR_SUCCESS` with an
identity-zero pad under it). So a wheel alone is player 1, and unplugging
it disconnects the slot at the next probe, as a pad does. The raw pad
published for the menu and the host actions (`publish_raw`) stays the
pad's. Joystick sources are not `InputRaw` sources (D11).

Tilt still runs after the merge and treats the result as a real pad
(`XBOX_TILT_SRC_PAD`), so a wheel always has the axis over tilt.

### D4. The device key

`[input.joy.<key>]`, with key = `<vvvv>_<pppp>`, the USB vendor and
product in lower-case hex (`046d_c24f`, a G29), from
`SDL_GetJoystickVendorForID` and `_ProductForID`, or DirectInput's
`DIPROP_VIDPID`. When both are 0 (some Bluetooth and virtual devices), the
key is `guid_` plus `SDL_GUIDToString` (32 hex digits).

Why not the SDL GUID always: it embeds the bus (USB or Bluetooth), a CRC
of the name and a driver signature. The same wheel would then get a new
table over another bus, in another SDL version, or under DirectInput,
which has no SDL GUID at all. Vendor and product are stable everywhere.
Two identical devices share a table. That is the right default (two of the
same pedal set do not occur), and the ids stay in the menu's Id row.

The axis numbers are the host's, which is a known limit. SDL on Linux
orders axes by evdev code, and DirectInput by `DIJOYSTATE2` field, so a
table written on one OS may need rebinding on the other. Configs are per
install, so this bites only a player who copies a config, or a game preset
(none ship; D13).

### D5. The binding model and the axis maths

A source is `axisN`, `buttonN` or `hatN_{up,down,left,right}`. A target
is a Duke control by `xbox_InputMap_ControlName` (`a`, `right_trigger`,
`dpad_up`, `start`, ...), a stick axis (`left_x`, `left_y`, `right_x`,
`right_y`), or a stick half (`left_x+`, `left_y-`, ...: one direction, 0
to full). `none` unbinds.

An axis reading `v` (-32768..32767) gives `x = clamp(v / 32767, -1, 1)`,
then `x = -x` under invert. The mode decides the unit input `t`:

- `full` (a wheel, a flight stick): signed. `t = |x|`, sign kept.
- `pedal` (an axis that rests at one end): `t = (x + 1) / 2`, from 0 at
  rest to 1 fully pressed. A pedal resting at +32767 is a pedal with
  invert, and capture sets that (D7).
- `upper`, `lower` (combined pedals on one centred axis, old wheels):
  `t = max(0, x)` or `max(0, -x)`.

Then, with dead zone `d`, range `r` and minimum `m` (fractions of travel):

    u   = t <= d ? 0 : min(1, (t - d) / (r - d))
    out = u == 0 ? 0 : m + (1 - m) * u

- `d` (dead zone, 0 to 0.5): at the centre for `full`, at the rest end
  otherwise. It absorbs a worn pot's jitter. Default 0 for `full` (wheels
  have no slop to hide), 0.02 for the pedal modes.
- `r` (range, `d + 0.05` to 1): the travel that gives full output, the
  saturation. A 900-degree wheel at `r = 0.3` reaches full lock at 270
  degrees, which is how players match a game tuned for a stick's short
  throw. Default 1.
- `m` (minimum output, 0 to 0.5): the anti-dead-zone. Xbox games apply
  their own stick dead zone (often a quarter of the travel), so the first
  quarter of the wheel would do nothing. `m` makes the smallest turn past
  `d` start at the game's threshold. Default 0.

Each rule is monotonic, the ends are exact (`t = 1` gives `out = 1`,
`t <= d` gives 0), and -32768 cannot overflow.

`out` (with its sign for `full`) is written by target:

- a stick axis: `round(out * 32767)`, signed (`full`), or 0..+32767 for a
  pedal mode, which is legal and means "pushes one way";
- a stick half: `+round(out * 32767)` or `-round(out * 32767)`;
- an analog control (A, B, X, Y, Black, White, the triggers):
  `round(out * 255)`. A pedal on A is a pressure-sensitive accelerator, as
  on the Duke;
- a digital control (D-pad, Start, Back, the thumbs): pressed when
  `out >= input.pad_threshold` (default 0.5).

A `full` axis on an analog or a digital target uses `|out|`. Buttons and
hat directions read 0 or 1 and go through the same targets, so a button on
`left_x-` is a full left.

### D6. Config syntax and layering

    [input.joy.046d_c24f]
    name = "Logitech G29 Driving Force Racing Wheel"   # the menu writes it; read for the log
    player = 1
    axis0 = "left_x"            # steering
    axis0_range = 0.5
    axis2 = "right_trigger"     # throttle
    axis2_mode = "pedal"
    axis2_invert = true
    axis3 = "left_trigger"      # brake
    axis3_mode = "pedal"
    axis3_invert = true
    button0 = "a"
    hat0_up = "dpad_up"

Flat keys in one table per device. `recomp_cfg` has no inline tables, and
flat keys are what `enhance_cfg_patch` writes, a key at a time.

Layering, as `[input.pad]`: a **source** is decided whole, its target and
its `_mode`, `_range`, `_dead_zone`, `_min` and `_invert`, by the highest
file that names `axisN` (or `buttonN`, `hatN_*`). A setting key with no
source key in the same file is an `[INPUT]` error line, and is ignored.
`axis0 = "none"` in the user file unbinds a binding from the defaults.
`player` and `as` are single keys, the highest file wins. A target bound
from two sources is fine, and merges (D3). There is no "taken above" rule,
because sources are per device and never collide across devices.

Errors are `[INPUT] config error:` lines through `say()`, never fatal, and
leave the rest applied, as `pad_scan_file` does. A `full`-mode axis whose
rest is at an end (|rest| > 0.75 of full) gets one line at open time,
"axis2 rests at -32768 in full mode: a pedal? (axis2_mode = "pedal")",
because that is the binding that would hold full lock.

`input.joysticks` (bool, default `true`, `RECOMP_INPUT_JOYSTICKS`, bound
with `enhance_cfg_bind_env` as `input.keyboard` is): `false` skips the list
and every open. It is a kill switch, not the opt-in. The opt-in is a
binding, so the default is neutral.

### D7. The menu: capture

Controls page, group **"Wheels and joysticks"**, after "Sticks". It is
shown when any joystick is listed, or the config binds any device, and on
Windows always (D9). Its rows:

- one row per device (`R_JOY`, a new row type): label the name, value
  `player 1, 4 bound`, `not bound`, or `unplugged` (bound but absent);
- Windows, until DirectInput runs: **"Look for wheels"** (an action).

A on a device opens its page, as a mod's detail page opens. While the
page is shown the backend opens every listed device (`xbox_JoyListen(1)`),
and it closes the unbound ones when the page is left. The page has:

- `Player` (choice 1 to 4);
- a row per Duke target, in an order that suits a racer first: Left stick
  X, Left stick Y, Right trigger, Left trigger, A, B, X, Y, Black, White,
  Right stick X, Right stick Y, the D-pad, Start, Back, L3, R3. The value
  is the source (`Axis 0`, `Button 3`, `Hat up`) or `-`;
- under a row bound to an axis, its tuning rows: `Mode`, `Range`,
  `Dead zone`, `Min output`, `Invert`, and an info row **`Now`**,
  `in 42% -> out 63%`, refreshed live, which is how a player tunes range
  and minimum without leaving the menu;
- info rows: `Type` (wheel, flight stick, throttle, other: SDL's
  `SDL_GetJoystickTypeForID`), `Id` (the key), `Axes / buttons / hats`;
- `Reset this device`, which removes its keys from the user file. X on a
  bound row clears it, as `clear_binding` does.

A on a target row starts the capture (a new `s_cap.what`, `CAP_JOY`), with
a prompt by target:

- a stick X axis: "Turn the wheel (or push the stick) to the **right**";
- a stick Y axis: "Push forward (up)";
- an analog control or a trigger: "Press the pedal or a button";
- a digital control: "Press a button".

The pure detector (`xbox_JoyCapture*` in `joy.c`, so `tests/input_joy`
drives it) works like this:

1. At arm it snapshots every axis of every open device as its rest.
   `CAP_RELEASE` waits until no joystick button or hat is held, as it
   waits for the pad and the keys.
2. A joystick button or hat direction newly pressed binds at once.
3. An axis is a candidate once `|v - rest| >= 0.25` of the travel (16384).
   The detector tracks each axis's peak. It binds the axis with the largest
   peak once that axis has been past the bar for 400 ms (`CHORD_MS`) or
   has come back under half the bar. A wheel turned and let go binds on
   the release, and a pedal held binds on the hold.
4. Noise: a device whose axes move by more than the bar at arm (a wheel
   still self-centring) re-snapshots for 300 ms before the step counts.

What it infers:

- On a stick target, a rest near the centre (`|rest| < 0.25`) gives
  `full`, with invert when the move went the other way from the prompt (a
  wheel whose right is negative). A rest near an end gives `pedal` on the
  stick half the prompt asked for (`left_y+`). This is how a throttle on a
  stick works.
- On an analog or a digital target, a rest at an end gives `pedal`, with
  invert when the rest is the + end. A rest near the centre gives `upper`
  or `lower` by the move's sign (combined pedals). A button gives a plain
  binding.
- The other settings keep their defaults. A re-capture keeps the
  source's range, dead zone and minimum when the source stays the same.

Esc, B on a pad, or the 10 s timeout cancels. A source already bound to
another target moves, with a status line ("Axis 0 moved from Left stick
Y"), because one source has one target. Pad buttons never bind here: this
page binds joysticks only, and the pad stays free to cancel and navigate.

Changes apply at once (`xbox_JoySetConfig`, a new config copied and
published, never freed, as `xbox_InputSetPadSetup` does) and are saved by
the menu's Save as differences. A device's keys are written whole (every
key of its table that differs from the defaults file), and a removed
binding is deleted. The page's dirty state follows each device's keys, as
`s_abase` follows actions.

### D8. Input core and the packet

`xbox_InputSetJoyHook(xbox_input_joy_fn)`, set by `xbox_JoySetConfig` when
any device has a binding and cleared when none has. `due()` treats a slot
with a bound device as connected, so the probe backoff never holds a
wheel's first turn. `xbox_InputTouchChanged`'s reset of `g_last_probe` is
reused on a joystick's arrival or removal (`xbox_JoyChanged`), so
`xbox_InputIsConnected` follows at once.

`xbox_input_backend_read_host` (the flip tick) does not merge joysticks.
The host actions and menu navigation read pads only (D11), and the flip
tick must not take `g_slot_lock` beyond its try.

### D9. Windows: DirectInput 8, on demand (phase 2)

**Can the SDL joystick path run next to XInput on Windows? Not today.**
Windows builds link no SDL3. `src/input/CMakeLists.txt` links
`xinput1_4` (mingw) or `xinput` (MSVC) and finds SDL3 only in its `else()`
branch, as do `src/video`, `src/apu` and `src/d3d`. The exe ships no
DLLs, and the CLI's Windows toolchain (llvm-mingw, NSIS) fetches no SDL.

Options:

- **A. DirectInput 8, loaded on demand (chosen).** `dinput8.dll` is in
  every Windows since XP and in Wine and Proton. Every wheel driver
  speaks it, and it is what PC racing games use. `joy_dinput.c` loads it
  with `LoadLibraryW` and `GetProcAddress("DirectInput8Create")`, so the
  stock exe neither imports nor loads it (`tests/input_xinput_imports`
  checks the import table and gains a "no `DINPUT8.dll`" case). The cost
  is about 500 lines of C COM (`lpVtbl` calls) and XInput filtering.
- **B. SDL3 linked into the Windows exe** (static, or `SDL3.dll` beside
  it), joystick subsystem only. One code path and SDL GUIDs. But it adds
  a third-party library to every Windows build: a CLI fetch and build step
  for llvm-mingw, wizard pins and the double-build check, a larger exe,
  and SDL's own XInput, RawInput and WGI threads next to our XInput reads.
  That is a toolchain change for one feature.
- **C. Windows.Gaming.Input `RawGameController`.** WinRT from C, Windows
  10 and later, and patchy in Wine.

A, phase 2 of this change, with the same model, config, menu and tests as
the SDL hosts:

- **Start:** the first time `xbox_JoySetConfig` sees a binding, or the
  menu's "Look for wheels". With neither, nothing loads.
- **Enumeration** runs on its own thread (`EnumDevices(DI8DEVCLASS_GAMECTRL,
  DIEDFL_ATTACHEDONLY)` can take seconds with some drivers), never on the
  poll thread. It runs at start and again on `WM_DEVICECHANGE`
  (`DBT_DEVNODES_CHANGED`, debounced 500 ms). The window procedures in
  `fb_present.c` and `d3d11_host_win32.c` call `xbox_JoyDevicesChanged()`.
- **XInput filter:** a device whose VID/PID matches a RawInput device name
  containing `IG_` (`GetRawInputDeviceList`, `RIDI_DEVICENAME`; SDL's own
  test) is skipped, so a pad and an Xbox-mode wheel stay on XInput only,
  and are never read twice. Wine names XInput devices the same way.
- **Open:** `SetDataFormat(&c_dfDIJoystick2)`;
  `SetCooperativeLevel(hwnd, DISCL_BACKGROUND | DISCL_NONEXCLUSIVE)` on the
  game's window (enumeration waits for it); `DIPROP_RANGE` -32768..32767,
  `DIPROP_DEADZONE` 0 and `DIPROP_SATURATION` 10000 per axis, so the
  driver shapes nothing and D5 does it all.
- **Read** (the poll thread, under an `SRWLOCK`): `Poll`, then
  `GetDeviceState`. On `DIERR_INPUTLOST` or `DIERR_NOTACQUIRED`, `Acquire`
  once and treat this read as idle. `DIERR_UNPLUGGED` closes the device.
  Axes are `lX lY lZ lRx lRy lRz rglSlider[0] rglSlider[1]`, as `axis0..7`.
  Buttons are `rgbButtons[0..63]`. POV hats in hundredths of a degree
  become SDL's hat bits (a pure helper, tested on every host).
- **Key:** `DIPROP_VIDPID`, so the same `046d_c24f` as on SDL hosts (D4).

Under Proton the Windows exe takes this path too, through Wine's
`dinput8`. The Deck runs native builds since 2026-11-28 (the SDL path),
so Proton is a check, not a target.

### D10. Environment keys and traces

- `RECOMP_INPUT_JOYSTICKS` (CONFIG, enhancements layer): `input.joysticks`,
  1/0, default 1. A `recomp_env.h` row, and a cat `docs/env.md` row.
- Trace flag `joy`: devices listed, opened and closed (key, name, type,
  counts), each binding applied at config time, the `as = "joystick"`
  skips, the DirectInput start and enumeration time, and, while capturing,
  the candidate axes once per 100 ms. `[JOY]` lines.

No other keys. The bindings are config only, like `[input.pad]`, which
has no env rows per control.

### D11. What joysticks do not reach (first version)

- `[input.actions]` and the chords: they name `InputRaw` sources, and a
  joystick has none. A later phase could add `joy:<key>:button3` names.
- Menu navigation: the menu reads `s_held` from pads and keys. A player
  with only a wheel uses the keyboard or mouse for the menu.
- `xbox_InputHostRaw`, the pad recorder (`enhance_padrec.c`) and the mods'
  `pad_seen`: they see the merged port state the title sees, through
  `xbox_InputGetState`, and that is enough.

### D12. Tests

- **`tests/input_joy`** (pure, every host, no SDL):
  - axis maths: each mode at -32768, -32767, 0, rest, both ends; dead zone,
    range and minimum edges; invert; monotonicity over a sweep; the
    clamps;
  - targets: stick, stick half, analog, digital at the threshold; buttons
    and hats;
  - the merge: per-axis larger magnitude against a pad stick, buttons ORed,
    analogs maxed, the change count;
  - the capture detector on scripted frames: a wheel turned right, turned
    left (invert), let go; a pedal from +32767 (pedal and invert), from
    -32768; a combined axis (upper and lower); a button; a hat; two axes
    moved (the larger wins); a self-centring wheel at arm; the timeout;
  - DirectInput helpers: POV to hat bits; the `IG_` matcher on device
    names; the VID/PID key;
  - the core with a fake backend (as `tests/pad_map` does): a bound device
    makes an empty slot connected, its removal disconnects at the next
    probe, the packet moves on a wheel-only change, an unbound device
    leaves every read bit for bit as without it, and the hook stays NULL
    with no binding.
- **`tests/enhance_joy`**: the three-file layering per source, `none`
  unbinding a defaults binding, settings without a source, bad modes,
  targets and ranges (lines and clamps), `player` and `as`, a `guid_` key,
  and `input.joysticks = false`.
- **`tests/input_joy_sdl`** (POSIX, SDL virtual devices, no window):
  - an SDL virtual wheel (`SDL_AttachVirtualJoystick`, type
    `SDL_JOYSTICK_TYPE_WHEEL`, VID/PID set, 6 axes, 16 buttons, 1 hat, no
    button or axis mask) asserts `SDL_IsGamepad` is false. If an SDL
    version maps virtual joysticks anyway, the test adds its VID/PID to
    `SDL_HINT_GAMECONTROLLER_IGNORE_DEVICES`, which hides it from the
    gamepad API only;
  - unbound: listed and not opened; slot masks and reads identical to the
    run without it;
  - bound: opened at the next rescan; steering, pedal and button reach
    slot 0's Duke state; detach disconnects; re-attach rebinds by key;
  - beside a virtual gamepad: the pad keeps slot 0 and its reads are bit
    for bit unchanged while the wheel is idle; the wheel's steering merges
    in;
  - `player = 2` feeds slot 1 only; `as = "joystick"` on a virtual
    gamepad moves it across, and without it the gamepad stays a pad;
  - capture through the menu-side API: listen, turn, bind;
  - `RECOMP_INPUT_JOYSTICKS=0`: nothing listed.
- **`tests/input_hotplug_sdl`** keeps passing unchanged, plus one case: an
  unbound virtual wheel attached through the whole sequence leaves every
  mask as it was.
- **Windows backend:** it builds in the Windows leg, and its pure parts are
  in `tests/input_joy`. Driving it needs a wheel, or a virtual joystick
  driver (vJoy) on the PC, which is an install the user decides on. The
  user's real wheel is the acceptance test.

### D13. Phases

1. **Model, config, menu, SDL hosts** (this change, phase 1): D1 to D8,
   D10 to D12. It reaches macOS, Linux and the Deck native, and Android.
2. **Windows DirectInput** (this change, phase 2, mergeable on its own):
   D9.
3. **Force feedback** (a later change): Duke rumble to the wheel (SDL
   haptics `SDL_OpenHapticFromJoystick` with a periodic or `LEFTRIGHT`
   effect; DirectInput `CreateEffect`, which needs `DISCL_EXCLUSIVE |
   DISCL_FOREGROUND`), then a mod API hook so a game's mod can give
   self-centring and road forces from its physics (Auto Modellista first).
4. **Later, on demand:** wheel buttons in `[input.actions]` and the menu;
   a response curve per axis; presets in a game's `config.default.toml`,
   with a host qualifier for the axis order (D4).

## Risks

- **Axis order differs across hosts (D4).** Bindings are per install.
  Documented, and the menu rebinds in seconds.
- **SDL's gamepad database grows.** A wheel that a future SDL maps as a
  gamepad moves to the pad path on its own. `as = "joystick"` brings it
  back, and the `joy` trace names the skip.
- **DirectInput enumeration stalls.** It runs on its own thread, never on
  the poll or window thread. A device found late joins at the next
  `DBT_DEVNODES_CHANGED`.
- **A pedal bound in `full` mode holds full lock.** Capture never does
  that, and a hand-written one gets the open-time line (D6).
- **The menu's capture with no pad:** a wheel-only player opens the menu
  with F10 or the mouse. Their first binding needs a keyboard, which a PC
  racing setup has.

Branches: toolkit `input/wheel` off `posix-host/portability` `da782882`,
in `wt/input-wheel/xboxrecomp`; cat `input/wheel` off `main` `74374bf0`
(this spec and the `docs/env.md` rows), in `wt/input-wheel/cat`.
