## Why

On 2026-12-07 the user asked whether steering wheels are supported and
whether they can be remapped from the overlay menu. Today they
are only partly supported, and they cannot be remapped:

- **Windows** reads controllers only through XInput
  (`src/input/xinput_device.c`, `_WIN32` branch). A wheel in Xbox mode (a
  G920 or G923 Xbox edition, a Thrustmaster TMX) works as a pad, with
  steering on the left stick X. A wheel that speaks only DirectInput (a G29
  PlayStation edition, most Fanatec bases, separate USB pedal sets) is not
  seen at all.
- **SDL hosts** (macOS, native Linux and the Deck, Android, iOS) use only
  `SDL_GetGamepads` and `SDL_OpenGamepad` (`rescan` and `open_device` in
  `xinput_device.c`). A wheel with no SDL gamepad mapping is ignored.
- **The menu** (`src/enhance/enhance_menu.c`, Controls page) rebinds host
  actions and mod controls with press-to-bind capture, and has the stick
  options (`input.pad_square_*`). It has no per-axis binding, range,
  invert or pedal mode. `[input.pad]` (`src/enhance/enhance_input.c`) maps
  pad sources to the Duke, but only from a gamepad.

Racing games are a large part of the pool (Auto Modellista, Burnout 3,
Quantum Redshift), and a wheel is how many players want to play them.
The tracker item (Auto Modellista's JP handling A/B on a real wheel) depends on
this.

User decisions (2026-12-07), binding on this change:

- **Shared layer.** A toolkit feature that every game gets with no
  per-game code.
- **Wheels, pedals, shifters and flight sticks** (SDL joysticks that are
  not gamepads) become an extra input source.
- **The menu binds them by capture**: turn the wheel to bind steering,
  press the pedal to bind throttle. Each axis gets range or saturation,
  dead zone, invert and a pedal (half-axis) mode. Buttons map to Duke
  buttons.
- **Saved per device** in the config, with the layering of `[input.pad]`.
- **Neutral for pads.** Stock behaviour does not change for pads, and
  host pads stay on everywhere.
- **Force feedback** (SDL haptics) is a later phase, not part of the first
  version.

## What Changes

Toolkit (`posix-host/portability`), game-agnostic:

- **A joystick model in `src/input`** (`joy.c`, pure). It holds the device
  bindings, the axis maths (full, pedal and half-axis modes, dead zone,
  range, minimum output, invert), the merge onto a Duke pad, and the
  capture detector the menu uses. `tests/input_joy` runs it on every host.
- **SDL joysticks next to the gamepads** (`xinput_device.c`, SDL
  branch). The rescan that opens gamepads also lists SDL joysticks for
  which `SDL_IsGamepad` is false. It opens only the devices that have
  bindings, or all of them while the menu's device page is open. Opening
  and closing stay on the thread that pumps SDL, under `g_slot_lock`.
- **The input core merges them** (`input_core.c` `probe`). A bound device
  feeds the slot its config names (default: player 1, slot 0). It merges
  axis by axis onto the mapped pad, before tilt, and moves the packet
  number on each change. A slot fed only by a joystick reads connected, as
  a slot fed only by the touch controls does. The hook is NULL while no
  device is bound, so a stock probe pays one pointer load.
- **Windows: DirectInput 8, loaded on demand** (`joy_dinput.c`, a second
  phase of this change). Windows builds link no SDL3 today, so the SDL
  joystick path cannot run there without a new third-party DLL or static
  library in every Windows build (design D9). `dinput8.dll` is loaded with
  `LoadLibrary` only when a binding exists or the menu asks it to look for
  wheels, so the stock exe neither imports it nor loads it. XInput devices
  are filtered out of the DirectInput list, so an Xbox pad or an Xbox-mode
  wheel stays on XInput, unchanged.
- **Config `[input.joy.<device>]`** (enhancements layer, `enhance_joy.c`).
  The device is named by vendor and product (`046d_c24f`), or by the SDL
  GUID when the host gives neither. A source key (`axis0`, `button3`,
  `hat0_up`) names a Duke target, with `axisN_mode`, `_range`,
  `_dead_zone`, `_min`, `_invert` beside it. Also `player`, `name`, and
  `as = "joystick"` for a wheel that SDL already maps as a gamepad. The
  highest file that names a source decides it, as `[input.pad]` does for a
  control.
- **One switch, `input.joysticks`** (default `true`, `RECOMP_INPUT_JOYSTICKS`).
  `false` keeps every joystick out, listing included. With it on and no
  bindings, nothing is opened, so nothing changes. `RECOMP_HOST_PAD=0`
  keeps joysticks out as it keeps pads out (goldens). A trace flag, `joy`.
- **The menu: "Wheels and joysticks"** on the Controls page. It lists the
  devices. Each device has a page with its player, a row per Duke control,
  bound by capture, and the tuning rows of a bound axis with a live in/out
  readout. Clear, reset, and Save as differences. On Windows the group has
  a "Look for wheels" action until DirectInput is started.
- **Docs.** `docs/runtime/config.md` gets an "Input: wheels and joysticks"
  section, and `src/input/README.md` a "Joysticks" section.

Cat (`main`): `docs/env.md` rows for `RECOMP_INPUT_JOYSTICKS` and the `joy`
trace flag, and this spec. BLiNX 2 ships no bindings.

No CLI change, and no game change. A game may ship a preset for a known
wheel in its `config.default.toml`, but none is part of this change.

Later phases, recorded here and in `tasks.md`:

- **Force feedback.** Duke rumble to the wheel as an SDL haptic (or
  DirectInput) periodic effect first. True force feedback from the
  game's physics needs a per-game mod hook.
- Wheel buttons as host actions and menu navigation, response curves,
  and per-host presets.

## Impact

- Stock and the goldens: unchanged. The golden harnesses set
  `RECOMP_HOST_PAD=0`, which keeps joysticks out. With no `[input.joy.*]`
  key, no joystick is opened, the core's hook stays NULL, and Windows
  never loads `dinput8.dll`.
- Pads: unchanged. The gamepad path skips no device unless the player sets
  `as = "joystick"` for it, and a joystick never takes a pad's slot.
- Hosts: macOS, Linux and the Deck (native), Android (USB OTG), and
  Windows from phase 2. iOS lists no wheels: its GameController framework
  exposes no generic joysticks to SDL.
- Tests: `tests/input_joy` (pure, every host), `tests/enhance_joy` (config
  layering), and `tests/input_joy_sdl` (an SDL virtual wheel: hot-plug,
  binding, the merge, an unchanged gamepad). Windows: the pure DirectInput
  helpers run in `tests/input_joy`. The backend itself needs a real wheel
  or a virtual driver on the PC (design D12).
- Feel: checked by the user on a real wheel, which the ctests
  cannot do.
