Branches: toolkit `input/wheel` off `posix-host/portability` `da782882`, in
`wt/input-wheel/xboxrecomp`; cat `input/wheel` off `main` `74374bf0`, in
`wt/input-wheel/cat`. No CLI or game branch.

Mac builds: `export DEVELOPER_DIR=/Library/Developer/CommandLineTools`,
under `lockf -t 3600 ~/.recomp-mac.lock`; `df -h /` first (the Mac keeps 40
GB free). ctests: `tests/posix_ctest.sh build/posix-ctest` in the toolkit
worktree. `SDL_AUDIODRIVER=dummy` for anything that runs.

## Phase 1: model, config, menu, SDL hosts

### 1. The pure model (D3, D5, D7)

- [x] 1.1 `src/input/joy.h`: `xbox_joy_raw`, `xbox_joy_info`, the binding
  and device config structs, the modes and targets, the key format, the
  hook type, `xbox_JoySetConfig`, `xbox_JoyWanted`, `xbox_JoyListen`,
  `xbox_JoyChanged`, the capture detector API.
- [x] 1.2 `joy.c`: the axis maths (D5) and the target writes; the clamps.
- [x] 1.3 `joy.c`: the per-axis merge and the change count (D3); the hook
  that reads the backend's `joy_read`.
- [x] 1.4 `joy.c`: the capture detector (D7) and its inference of mode and
  invert.
- [x] 1.5 `joy.c`: the DirectInput pure helpers (POV to hat, the `IG_`
  matcher, the VID/PID key), so phase 2 only adds the COM side.
- [x] 1.6 `tests/input_joy` (D12, pure and fake-backend cases);
  `docs/reset-statics.md` rows; `src/input/README.md` "Joysticks".

### 2. The input core (D3, D8)

- [x] 2.1 `input_backend.h`: `joy_list`, `joy_read`, `joy_peek` at the end
  of the struct (NULL in fakes).
- [x] 2.2 `input_core.c`: `xbox_InputSetJoyHook`; the merge in `probe`
  after `map_raw` and before tilt; connected with no pad; `due()`; the
  packet.
- [x] 2.3 `tests/input_joy` core cases: bit-exact with no binding, a slot
  fed by a wheel alone, the packet.

### 3. SDL (D1, D2)

- [x] 3.1 `xinput_device.c` SDL branch: `g_joy[]`, the second pass of
  `rescan`, open and close by `xbox_JoyWanted`, the published list, the
  rest values, `joy_read` and `joy_peek`.
- [x] 3.2 `open_device`: skip a gamepad whose VID/PID has
  `as = "joystick"`.
- [x] 3.3 `tests/input_joy_sdl` (D12); one case in `tests/input_hotplug_sdl`
  (an unbound wheel changes no mask).

### 4. Config and env (D6, D10)

- [x] 4.1 `src/enhance/enhance_joy.c`/`.h`: `[input.joy.*]` scan per file,
  per-source layering, lines, `player`, `as`, `name`; `input.joysticks`
  and its env bind; publish to `joy.c`; get and set for the menu; the
  device's keys for Save.
- [x] 4.2 `recomp_env.h`: `RECOMP_INPUT_JOYSTICKS` (CONFIG), trace `joy`.
- [x] 4.3 `tests/enhance_joy`.
- [x] 4.4 `docs/runtime/config.md`: "Input: wheels and joysticks" (keys,
  modes, the maths, an example, the axis-order limit, Windows on demand).
- [x] 4.5 cat `docs/env.md`: the `RECOMP_INPUT_JOYSTICKS` row and the
  `joy` trace row.

### 5. The menu (D7)

- [x] 5.1 `enhance_menu.c`: the "Wheels and joysticks" group, `R_JOY` rows,
  the device page (player, target rows, tuning rows, `Now`, info, reset),
  listen while the page is shown.
- [x] 5.2 `CAP_JOY`: prompts, the detector, move-on-rebind, cancel by Esc
  or B or timeout; live apply; Save and dirty state per device.
- [x] 5.3 Menu ctest cases where the menu's tests reach (a fake device
  list and fake frames through capture to a saved key).

### 6. Gates (phase 1)

- [ ] 6.1 Mac build; `tests/posix_ctest.sh build/posix-ctest` 0 FAIL;
  `pytest tools/recomp tools/disasm` only if tools changed. Partial
  (2026-12-07): every test dir that links the changed files built and
  passed on the Mac (46 suites, below the toolkit's 7 GB full run); the
  full script waits for disk room (the Mac had 46 GB free, the full suite
  takes about 7 GB, the floor is 40 GB). No tools changed.
- [ ] 6.2 Stock checks for the orchestrator at merge: goldens (it touches
  input), with `RECOMP_HOST_PAD=0` as always; build-all.
- [x] 6.3 `notes/input-wheel/merge-note.md` (in the worktree's NOTES.md
  until merge): the squash messages, the gates, what the user should try
  with a wheel.

## Phase 2: Windows DirectInput (D9)

- [ ] 7.1 `src/input/joy_dinput.c` (Windows only): load on demand, the
  enumeration thread, the XInput filter, open with the properties, read
  under an `SRWLOCK`, unplug; `joy_list`, `joy_read`, `joy_peek` in the
  XInput backend's struct.
- [ ] 7.2 `fb_present.c` and `d3d11_host_win32.c`: `WM_DEVICECHANGE` to
  `xbox_JoyDevicesChanged`; the game window's HWND for the cooperative
  level.
- [ ] 7.3 The menu's "Look for wheels" action on Windows.
- [ ] 7.4 `tests/input_xinput_imports`: no `DINPUT8.dll` import.
- [ ] 7.5 Windows leg builds (the orchestrator's build-all); the D3D11
  golden on the PC; the user's wheel (or vJoy, if the user installs it) on
  the PC.
- [ ] 7.6 A Proton check on the Windows exe (Wine's `dinput8`), not a
  blocker.

## Phase 3 and later (separate changes)

- [ ] 8.1 Force feedback: Duke rumble to the wheel (SDL haptics; DirectInput
  effects with exclusive foreground access), then a mod API hook for
  physics forces (Auto Modellista first).
- [ ] 8.2 Wheel buttons in `[input.actions]` and menu navigation.
- [ ] 8.3 A response curve per axis; game presets with a host qualifier.
