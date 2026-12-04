Branches: toolkit `input/touch-controls` off `posix-host/portability`
`6a6d72f8`, in `wt/touch/xboxrecomp`. The cat branch `touch-controls`
holds this spec and the `docs/env.md` rows. Blinx needs no branch until
section 7.

Mac builds use `export DEVELOPER_DIR=/Library/Developer/CommandLineTools`,
under `lockf -t 3600 ~/.recomp-mac.lock`. iOS builds set
`DEVELOPER_DIR=/Applications/Xcode.app/Contents/Developer` per command, as
in blinx's `ipados-port`. Run `df -h /` before anything that writes more
than 1 GB. No sound on the Mac (`SDL_AUDIODRIVER=dummy`). Runs and
screenshots go to `runs/touch-controls/`. Every merge gets a review.

## 1. The pure core (D1, D3, D5, D6)

- [x] 1.1 `src/input/touch.h`: the control enum and names, and these
  structs: `xbox_touch_config`, `xbox_touch_layout` (resolved, in
  points), `xbox_touch_inputs`, the finger table, and the draw snapshot
  (in points). Also the `xbox_Touch*` API of D4 and D7.
- [x] 1.2 `touch.c`: the default layout table; parsing helpers for an
  override (`[x, y]` or `[x, y, size]`), for hide names and for the
  opacity and scale clamps, each returning a refusal message; resolution
  against a safe area (scale, size clamp, centre clamp).
- [x] 1.3 `touch.c`: hit zones, nearest-centre capture, the button slide,
  the stick deflection (0.85 reach, 0.08 radial deadzone, Y up), D-pad
  sectors, and the Duke state built from the held fingers.
- [x] 1.4 `touch.c`: the published pad (raw through
  `xbox_PadRawFromGamepad`, packet on change, spin lock) and the `live`
  atomic; `xbox_TouchLive`, `xbox_TouchRead`.
- [x] 1.5 `touch.c`: `xbox_touch_vis_step`, the D6 machine, with release on
  hide before `live` drops, and the transition log lines.
- [x] 1.6 `tests/input_touch`: layout, hit tests, stick and D-pad, and
  state machine cases (D11), with the four reference safe areas.
- [x] 1.7 `docs/reset-statics.md` rows for `touch.c`; `src/input/README.md`
  gets a "Touch controls" section.

## 2. Into the input core (D4)

- [x] 2.1 `input_core.c`: substitution in `probe` and
  `xbox_input_backend_read_host`; `due` true while live;
  `xbox_InputTouchChanged()` clears slot 0's probe time.
- [x] 2.2 `tests/input_touch` core cases with a fake backend: connected
  while live, the Duke state through `GetState` and `GetPadState`, the
  packet, a backend pad wins, hide disconnects, `IsConnected`,
  `read_host`, and stock call counts unchanged while off.
- [x] 2.3 Mac build; `tests/posix_ctest.sh build/posix-ctest` reports
  0 FAIL.
  Done in 6.1.
## 3. Drawing (D8)

- [x] 3.1 `nv2a_overlay.h` and `.c`: `NV2A_OVL_TOUCH` between PADREC and
  TOAST (room 4096/64, name "touch"); `struct nv2a_ovl_touch`.
  Done with room 16384/4: the feathered rings and discs take about 4.5
  indices per vertex, and a full pad at 2160 lines passes 4096 vertices.
- [x] 3.2 `nv2a_overlay_touch.c`: `nv2a_overlay_touch_draw` (buttons,
  pills, stick ring and knob, D-pad arms, glyphs from
  `nv2a_ovl_glyph_src(XBOX_PAD_FAMILY_XBOX, …)`, pressed colour and alpha);
  glyphs through the atlas's symbol and text faces; White drawn at the
  left (x 0.18) and Black at the right (0.82), where the pad map puts
  them, swapping the D3 table's two rows;
  `kernel/CMakeLists.txt` under `XBOXRECOMP_ENHANCE`.
- [x] 3.3 `tests/overlay`: TOUCH list and reference-raster checksums for
  the three fixed snapshots at 720 and 2160 lines; disarmed allocates
  nothing. `reset-statics.md` rows. Done with one snapshot (a full pad,
  some pressed, a stick pushed) at both heights, plus opacity, NULL and
  empty-set cases.

## 4. The SDL feed and the window loop (D2, D6, D7, D10)

- [x] 4.1 `touch_sdl.c`: finger events (direct devices only, 10 fingers,
  cancel), safe-area and focus events, the touch-to-mouse hint at the
  first sync while on, the `touch_test` mouse finger, and the pointer
  routing in `MENU` (click on lift within 12 pt; drag gives wheel steps
  per 40 pt). `xbox_TouchSdlSync` returns whether the snapshot moved.
- [x] 4.2 `fb_present_sdl.c`: a host-neutral helper that gathers
  `xbox_touch_inputs` from what `controller_notice` reads today; the event
  feed and the per-pass sync under `XBOXRECOMP_ENHANCE`; the snapshot
  converted to output pixels (density, `nv2a_overlay_to_output`) and
  published through `nv2a_overlay_touch_draw` or hidden;
  `controller_notice` only in `OFF`; release on `xbox_HostSuspend`.
- [x] 4.3 `ios_notice.m`: `xbox_IosTouchSetup(win)` setting
  `multipleTouchEnabled`, only if the device test (6.2) shows SDL's view
  lacks it. SDL3's UIKit view already sets `multipleTouchEnabled = YES`,
  so this is most likely a no-op: confirm two fingers at once on the
  device (stick + button) and drop the task.
  Not needed: the user held the stick and a button at once on the iPad (2026-12-03), so SDL's view already takes several fingers.
- [x] 4.4 Check the iOS window is fullscreen, so the home-indicator hint is
  `2` by SDL's default. Set it explicitly only if not. Also check the
  system gestures are deferred at the top edge (SDL's
  `preferredScreenEdgesDeferringSystemGestures` answers `UIRectEdgeAll`
  for a fullscreen window): LT, RT, Back, Menu and Start sit about 11 pt
  from the top on an iPhone in landscape, where Control Centre and
  Notification Centre swipes start.
  Seen on the iPad (2026-12-03): nothing sits under the home indicator or the system's edge gestures; no code needed.
- [x] 4.5 `tests/input_touch` menu cases: the lift on `menu`, and tap and
  drag in `MENU` against `pointer.c`.

## 5. Config, the menu and docs (D7, D9)

- [x] 5.1 `recomp_env.h` rows: `TOUCH_CONTROLS`, `TOUCH_OPACITY`,
  `TOUCH_SCALE` (CONFIG), `TOUCH_TEST` (DEBUG), `TOUCH` (TRACE); cat
  `docs/env.md` rows, and the count in its Config paragraph;
  `tests/recomp_env_list` passes.
- [x] 5.2 `enhance_touch.c`: read and bind the keys (`auto` per host), log
  refusals, publish the config, arm the layer, install the menu callback;
  call it from `enhance.c` after the overlay arm and before the window
  loop. `enhance_cfg_mark_read_prefix("touch.layout.")`.
- [x] 5.3 `enhance_actions.c`: factor the `menu.open` branch of
  `toolkit_fire` into `enhance_actions_request_menu()`, and log
  `[ACTION] menu.open via touch`.
- [x] 5.4 Menu, Controls page: "Touch controls", "Touch opacity" and
  "Touch size" rows, live; `tests/enhance_menu` checks the rows.
- [x] 5.5 `docs/runtime/config.md`: a "Touch controls" section (keys, the
  layout format with the default table, the show/hide rules, the menu by
  touch, `touch_test`), plus rows in the key table.
  `docs/reset-statics.md` rows for `touch_sdl.c` and `enhance_touch.c`.

## 6. Gates and device tests

- [x] 6.1 Mac: build; `posix_ctest.sh build/posix-ctest` reports 0 FAIL.
  BLiNX 1 Metal `@attract` against the toolkit worktree: no `[TOUCH]` line,
  stock input. Then with `touch.controls = "on"` and
  `RECOMP_DEBUG=touch_test`: the controls draw over the game, the mouse
  drives the stick and buttons, and the menu works by click and drag.
  Take window shots.
  Slimmed per the merge-gate rule (2026-12-02): toolkit 9094cac6, `input_touch` 646 checks and `enhance_menu` 3207 checks, 0 failed; `overlay`, `recomp_env_list` and `reset_statics` pass (the full run had one `overlay` timing failure under load, 3/3 on rerun). BLiNX 1 builds for the Mac. The `touch_test` window shots were replaced by the user's iPad test.
- [x] 6.2 iOS: BLiNX 1 builds for `iphoneos` and the Simulator. The user
  runs the device test in design.md on the iPad Pro M4 and on the iPhone
  17 Pro. Screenshots and logs go to `runs/touch-controls/device/`.
  BLiNX 1 built for `iphoneos` and run on the iPad Pro M4 by the user (2026-12-03): "they feel and behave nicely"; the hint fix was retested and approved. The iPhone was not tried; optional.
- [x] 6.3 Tune the default layout and sizes from 6.2. Update the D3 table,
  the defaults in `touch.c` and the ctest's reference checks together.
  No change: the user found the default layout good on the iPad. A layout editor is the tracker item.
- [x] 6.4 D3D11: on the Deck, the Linux (dxvk-native) BLiNX 1 build with
  `touch.controls = "on"` and `touch_test`. The controls draw on D3D11 and
  respond to the Deck's touch screen. A shot goes next to the Metal one.
  Dropped by the user (2026-12-03): on the Deck `auto` is off and its own pad hides the controls anyway. The drawing goes through the overlay path D3D11 already draws.
- [x] 6.5 Targeted cross-game checks (`input_core.c` changed): the BLiNX 2
  Metal golden on the Mac, and a BLiNX 2 Proton run on the Deck through
  `blinx2 bench` (stock: touch off). Then
  `TOOLKIT=wt/touch/xboxrecomp sh notes/build-all.sh`.
  Left to the release round's sweep (merge-gate rule, 2026-12-02). BLiNX 1 ran stock on the Windows PC (native D3D11, toolkit d5729733) with touch off: demo at 26.601 s (stock 26.569 s), 27/28 mirrors, 0/3438 present mismatches, no `[TOUCH]` line (`blinx/bench-logs/20261203-115638`, `-120524`).
- [x] 6.6 Review; its fixes go back to this branch's agent. Fixed on
  the toolkit branch: the menu by touch while a pad or a key hides the
  controls, and the hint gated on the machine (out of `OFF`) instead of
  the config; the probe's touch race in `input_core.c`; the finger that
  brings the controls back from `HIDDEN_KEY` also plays; `menu` refused in
  `touch.hide`; the Touch rows only where touch can work; a rotation under
  a held finger lets go. Left as they are: `read_place`'s per-file
  refusals (each already logs its line); clipping over the black bars
  under `present.surface = "internal"` (a follow-up, 7.3, and noted in
  config.md); the gesture and multi-touch checks wait for the device (4.3,
  4.4).

## 7. After the merge

- [x] 7.1 blinx: a touch-controls section in the iPad guide (the keys,
  hiding a control, the menu by touch).
  blinx `ios/touch-docs` (47b4f80, 058d2b7).
- [x] 7.2 blinx `config.default.toml`: hide the controls BLiNX 1 never
  reads, if 6.2 shows any.
  Nothing hidden: the iPad test showed no control BLiNX 1 doesn't use.
- [x] 7.3 TASKS.md follow-ups: a Win32 `WM_POINTER` feed; Android
  to check `auto` and the feed; per-game hide lists for BLiNX 2
  and Auto Modellista when they reach iOS; under `present.surface =
  "internal"` (gamescope's default) controls over the black bars are
  clipped by the output clip rect (`touch_out` in `fb_present_sdl.c`), so
  the Deck with `touch.controls = "on"` loses their outer parts; the
  first `build-all.sh` round compiles `touch.c` for Windows (llvm-mingw)
  for the first time.
  In cat TASKS.md with the merge.