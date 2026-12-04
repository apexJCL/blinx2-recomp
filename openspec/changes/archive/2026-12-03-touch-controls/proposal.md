## Why

BLiNX 1 runs on the iPad Pro M4 and on the iPhone 17 Pro (blinx
`openspec/changes/ipados-port`, M1 and M2), but only with a game
controller. Without one, the app shows a UIKit banner, "Connect a game
controller" (toolkit `src/video/ios_notice.m`, `controller_notice` in
`src/video/fb_present_sdl.c`), and the game cannot be played. Most iPhone
players and many iPad players have no pad with them. BLiNX 2 and Auto
Modellista will reach iOS next, and Android later. The same
problem then exists there. So the fix belongs in the shared layer, not in a
game.

User decisions (2026-12-03), binding on this change:

- **When.** The controls show automatically whenever no controller is
  connected, in place of the banner. They hide as soon as a pad connects
  or a hardware key is pressed (the banner's rule: a keyboard counts only
  once it has sent a key). They come back when the pad disconnects. A
  config key turns them off, and the banner then behaves as it does today.
  On hosts other than iOS the feature is off by default and changes
  nothing (the opt-in rule). The code is host-neutral so that Android can
  use it.
- **Layout.** The controls are the full Xbox pad: both sticks, the D-pad,
  A/B/X/Y, LT/RT (a press gives full travel), Black/White, Start/Back, and
  a button of their own that opens the in-game menu. The default layout is
  the same for every game. A game's `config.default.toml` (or the
  player's `config.toml`) can hide controls the game never uses, and can
  move or resize them.
- **Design direction.** Touches are read from SDL3 finger events, with
  SDL's touch-to-mouse synthesis turned off. The controls are drawn
  through the toolkit's own overlay (`nv2a_overlay`, microui), not in
  UIKit views. Their state reaches the input core as one more source and
  arrives at the title as the virtual Xbox pad on port 1, as a physical
  pad would. Several fingers can be down at once. The controls are
  semi-transparent and sized for thumbs. They respect the safe area, and
  may sit over the 4:3 pillarbox bars.

## What Changes

Toolkit (`posix-host/portability`), game-agnostic:

- **A touch pad source in `src/input`.**
  - `touch.c` has no SDL and no overlay. It holds the layout (defaults,
    overrides, hide list, resolution against a safe area), the hit tests,
    the stick and D-pad math, the show/hide state machine and the
    published pad.
  - `touch_sdl.c` decodes SDL finger events, reads the safe area and
    turns the touch-to-mouse hint off. While the menu is open it sends a
    tap to the menu's pointer as a click and a drag as wheel steps.
  - `input_core.c` reads the touch pad as the host pad on slot 0 while
    the controls are shown and no backend pad answers there. Every reader
    sees it: `xbox_InputGetState`, the titles' own glue through
    `xbox_InputGetPadState`, `xbox_InputIsConnected` and
    `xbox_InputHostRaw` (BLiNX 1's and BLiNX 2's `pad_input.c`), the
    flip tick's `xbox_input_backend_read_host`, the host actions and the
    menu. No game code changes.
- **A new overlay layer, `NV2A_OVL_TOUCH`.** It sits under the toasts and
  the menu. `nv2a_overlay_touch.c` draws it from a plain snapshot: circles,
  rings and the input font's pad glyphs, at `touch.opacity`, with pressed
  feedback. Metal, D3D11 and the SDL renderer already draw every visible
  layer, so the new layer needs no backend code.
- **Who shows what.** One state machine decides between the controls, the
  banner and nothing. The banner is shown only when the touch controls are
  off (by key, in a build without `XBOXRECOMP_ENHANCE`, or when the
  overlay failed to arm).
- **The menu control.** A finger lifted on the menu button asks for the
  menu (`enhance_actions_request_menu`), which is what the `menu.open`
  action does. While the menu is open, the controls are hidden and touches
  drive the menu's pointer.
- **Config keys** in `[touch]`: `touch.controls` (`auto`/`on`/`off`;
  `auto` is on for iOS and Android and off everywhere else),
  `touch.opacity`, `touch.scale`, `touch.hide`, and
  `touch.layout.<control>`. They have environment overrides
  `RECOMP_TOUCH_CONTROLS`, `RECOMP_TOUCH_OPACITY` and `RECOMP_TOUCH_SCALE`.
  The Controls page of the menu gets three rows for them.
- **Debug and trace.** `RECOMP_DEBUG=touch_test` shows the controls with a
  pad or keyboard present, and makes the left mouse button act as a
  finger, for the Mac and for the Deck's touch screen. `RECOMP_TRACE=touch`
  logs finger captures and state changes.
- **Tests.** `tests/input_touch` covers layout parsing and resolution, hit
  tests, stick and D-pad math, the state machine, and the slot-0 handover
  through a fake backend. `tests/overlay` gets a TOUCH layer checksum.
  `docs/reset-statics.md` gets rows for the new statics.

BLiNX 1 (blinx `main`): there is no code change. The iPad guide gets a
touch section. `config.default.toml` may hide controls the game never
reads, once the device tests show which ones those are.

## Capabilities

### New Capabilities
- None (`skip_specs: true`). This is a new input source and overlay layer
  of the toolkit. The keys are documented in `docs/runtime/config.md`.

### Modified Capabilities
- None.

## Impact

- Toolkit: `src/input/` (`touch.{c,h}`, `touch_sdl.{c,h}`,
  `input_core.c`, `CMakeLists.txt`, `README.md`), `src/kernel/`
  (`nv2a_overlay.{c,h}`, `nv2a_overlay_touch.c`, `CMakeLists.txt`),
  `src/enhance/` (`enhance_touch.{c,h}`, `enhance.c`, `enhance_cfg.c`,
  `enhance_actions.{c,h}`, `enhance_menu.c`), `src/video/fb_present_sdl.c`,
  `src/platform/recomp_env.h`, `docs/runtime/config.md`,
  `docs/reset-statics.md`, `tests/input_touch/`, `tests/overlay/`.
- cat: `docs/env.md` rows (the shared env table).
- blinx: the iPad guide; maybe `packaging/config.default.toml`.
- Stock runs on macOS, Linux and Windows: `touch.controls` resolves to off.
  The input core then pays one relaxed atomic load per probe, and nothing
  else runs. Goldens are unchanged by construction. The gates still run the
  BLiNX 2 Metal golden and a Proton run, because `input_core.c` changes.
- Windows: everything compiles, but there is no finger feed yet. A Win32
  `WM_POINTER` feed is a follow-up.
- Non-goals: a portrait layout, a layout editor on the screen, haptics,
  gyro aiming, per-game touch code, and Android itself (brings
  the build; this change keeps the code ready for it).
