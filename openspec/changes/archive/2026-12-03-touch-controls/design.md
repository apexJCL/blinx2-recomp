## Context

The code below is read at toolkit `posix-host/portability` `6a6d72f8`.

| Fact | Source |
|---|---|
| The banner. `controller_notice` (iOS only) runs once per loop pass. It starts 3 s after the title's first host-pad read (`xbox_InputSdlFirstReadMs`) and rechecks every 250 ms. It shows when no SDL pad is open (`xbox_InputSdlPadsOpen`) and no keyboard is in use. A keyboard is in use when `xbox_InputKeyboardOn() && SDL_HasKeyboard() && key_seen`, and `key_seen` is set by any `SDL_EVENT_KEY_DOWN` in the loop | `src/video/fb_present_sdl.c:981-1031`, `:1308` |
| The banner is a UIKit view over SDL's root view, on the main thread | `src/video/ios_notice.m` |
| Threads. The process main thread runs the SDL window, the one event loop (`SDL_WaitEventTimeout`, 100 ms) and the presents. The guest runs on the `guest-main` pthread. Every event goes to `xbox_InputSdlEvent`, `xbox_InputSdlMouseEvent` and `xbox_InputSdlTextEvent`. After the events come the per-pass syncs (`xbox_InputSdlMouseSync`, `xbox_InputSdlPadSync`, `controller_notice`, `xbox_IosWindowFit`) | `fb_present_sdl.c:1295-1355` |
| Input core. A backend reads a slot raw (`InputRaw`: `src[INPUT_SRC_COUNT]` 0..32767, plus `lx ly rx ry`). `input_core.c` applies the pad map (`[input.pad]`, identity by default) and caches whether each slot is connected. A slot last seen disconnected is probed again only after `XBOX_INPUT_PROBE_MS` (1000 ms). The keyboard merges onto port 0 (`g_be->keyboard`, then `xbox_InputMergeKbm`) | `src/input/input_core.c`, `input_backend.h` |
| Readers of a host slot: `xbox_InputGetState` (the default glue), `xbox_InputGetPadState`, `xbox_InputIsConnected`, `xbox_InputHostRaw` and `xbox_InputHostExtra` (the glue of BLiNX 1 and BLiNX 2 in `pad_input.c`, which maps host slots to guest ports through `pad_slots`), and `xbox_input_backend_read_host` (the flip tick of the host actions and the menu) | blinx `src/pad_input.c:740`, `:1197-1210`; `src/enhance/enhance_actions.c:1031` |
| `xbox_PadRawFromGamepad(const XBOX_GAMEPAD *, extra, InputRaw *)` inverts the identity map: a Duke state made into raw comes back as the same Duke state | `src/input/pad_map.h:172` |
| Menu requests. The `menu.open` action sets `s_menu_req` when the menu hook is armed, and otherwise toasts "Menu is off (menu.enabled)". The menu takes the request with `enhance_actions_menu_request()`. The same request closes an open menu | `enhance_actions.c:282-320`, `:2276`; `enhance_menu.c:10360-10400` |
| Menu pointer. `pointer.c` keeps a seqlocked snapshot with one writer (the window's thread) and one reader (the menu). Presses are recorded with their place, so a press and release between two takes still count | `src/input/pointer.h` |
| Today SDL's touch-to-mouse synthesis feeds that pointer on iOS (`pointer_event` takes every mouse event). The mouse look source already ignores `SDL_TOUCH_MOUSEID` | `src/input/mouse_sdl.c:83-125` |
| Overlay. Layers are triple-buffered draw lists with one writer each. Presenters draw every visible layer in enum order: the SDL renderer (`ovl_draw`), Metal (`fbm_present`'s lists) and D3D11 (`nv2a_pb_d3d11.c`). A list is in output pixels of the placement (the whole drawable). The overlay exists only with `XBOXRECOMP_ENHANCE`. The SDL loop polls it and redraws when `nv2a_overlay_poll`'s value moves | `src/kernel/nv2a_overlay.h`; `fb_present_sdl.c:705-840`, `:1471` |
| Pad glyphs: `nv2a_ovl_glyph_src(family, src)` covers every `InputSource`, plus `NV2A_OVL_SRC_DPAD`, `_LSTICK` and `_RSTICK`. Lucide icons are in the menu's subset | `src/kernel/nv2a_overlay_glyph.h` |
| Config. `enhance_cfg_*` reads the layered TOML subset (arrays of scalars allowed, no inline tables), and `enhance_cfg_bind_env` gives a key its `recomp_env` override. Keys are documented in `docs/runtime/config.md` | `src/enhance/enhance_cfg.h` |
| SDL 3.4 (the Mac's Homebrew SDL and the iOS pin, 3.4.18) has `SDL_EVENT_FINGER_{DOWN,UP,MOTION,CANCELED}` (normalised window coordinates, `fingerID`, `touchID`), `SDL_GetTouchDeviceType` (`SDL_TOUCH_DEVICE_DIRECT` for a screen), `SDL_GetWindowSafeArea` with `SDL_EVENT_WINDOW_SAFE_AREA_CHANGED`, `SDL_HINT_TOUCH_MOUSE_EVENTS` (any time) and `SDL_HINT_IOS_HIDE_HOME_INDICATOR` (`2`, the fullscreen default: the first swipe from the bottom edge only shows the bar) | SDL3 headers |
| Games build with `XBOXRECOMP_ENHANCE=ON` (BLiNX 1 `CMakeLists.txt:68`, `stock_cmake`) and ship `menu.enabled = true` | blinx `packaging/config.default.toml` |

## Goals / non-goals

- **Goals.** With no controller, BLiNX 1 can be played to the end on the
  iPad Pro M4 and the iPhone 17 Pro with on-screen controls. The controls
  reach every title as host slot 0, with no game code. A pad or a key hides
  them at once. The menu opens from the screen and can be used by touch.
  Stock behaviour is unchanged on every host where `touch.controls` is off,
  which is every host except iOS and Android by default.
- **Non-goals.** A portrait layout (the iOS app is landscape only). Moving
  controls by dragging them on the screen. Haptics. Gyro. A touch-pad look
  area. A Win32 finger feed (follow-up). The Android build itself.
  

## Decision 1: modules and files

| File | Library | Holds |
|---|---|---|
| `src/input/touch.h`, `touch.c` | `xbox_input`, every host | The control table, the default layout, override parsing helpers (strings and numbers in; no `enhance_cfg`), resolution against a safe area, the hit tests, the stick and D-pad math, the finger table, the show/hide state machine, the published pad (`InputRaw` plus a packet), and the draw snapshot. No SDL, overlay or clock calls: the caller passes `now_ms`. This is what `tests/input_touch` links |
| `src/input/touch_sdl.h`, `touch_sdl.c` | `xbox_input`, SDL hosts | `xbox_TouchSdlEvent(ev)` (finger, safe-area and focus events; the mouse too under `touch_test`), and `xbox_TouchSdlSync(win, const struct xbox_touch_inputs *)` once per pass. The sync reads the safe area and pixel density, sets the touch-to-mouse hint, steps the state machine, and returns 1 when the draw snapshot moved |
| `src/input/input_core.c` | `xbox_input` | Takes the touch pad as slot 0's raw read (Decision 4) |
| `src/kernel/nv2a_overlay_touch.c` | `xbox_kernel`, `XBOXRECOMP_ENHANCE` only | `nv2a_overlay_touch_draw(const struct nv2a_ovl_touch *)` composes the TOUCH layer from a plain snapshot. The snapshot struct lives in `nv2a_overlay.h`, so the kernel never includes `src/input` |
| `src/enhance/enhance_touch.c`, `.h` | `xbox_enhance` | Reads the `touch.*` keys and builds the `xbox_touch_config` (logging refusals), arms `NV2A_OVL_TOUCH`, installs the menu callback, and provides the menu rows |
| `src/video/fb_present_sdl.c` | `xbox_video` | Feeds events, runs the per-pass sync, chooses touch or banner, and under `XBOXRECOMP_ENHANCE` publishes the snapshot through `nv2a_overlay_touch_draw` |

The window code never links the enhance layer. That rule holds today:
`fb_present_sdl.c` talks to `xbox_input` and `nv2a_overlay`, and
`enhance` talks to both.

## Decision 2: data flow and threading

```
main thread (window loop)                          guest / poll thread, flip tick
-------------------------                          ------------------------------
SDL_EVENT_FINGER_* ─► touch_sdl: point in output px
                      ─► touch.c finger table: capture, hit, stick, D-pad
                      ─► Duke state ─► xbox_PadRawFromGamepad ─► InputRaw
                      ─► publish {raw, packet} under spin lock ─────► input_core probe(slot 0):
                                                                       backend says "no pad" and
                                                                       touch live ⇒ raw = touch,
                                                                       connected, pad map applied
per pass: xbox_TouchSdlSync ─► state machine ─► live flag (atomic) ──► due()/IsConnected/read_host
          snapshot moved? ─► nv2a_overlay_touch_draw (TOUCH writer) ─► presenter (Metal/D3D11/SDL)
menu button lifted ─► menu callback ─► enhance_actions_request_menu (atomic) ─► menu step
menu open: finger ─► xbox_InputPointerSdl* (window thread is the pointer's writer already)
```

- **One writer.** Every touch write (the finger table, the state machine,
  the published pad, the TOUCH layer) happens on the main thread, which
  already owns the SDL events and the pointer. The readers only copy.
- **The published pad** is `{InputRaw raw; DWORD packet;}` behind a spin
  lock held for one struct copy, like `g_raw` in `input_core.c`. The packet
  moves on every change of the raw state, so titles that detect edges by
  packet number see each press. A separate atomic `live` flag (shown and
  configured) is what the stock path reads, with one relaxed load.
- **The configuration** (`xbox_touch_config`: enabled, opacity, scale,
  hidden mask, per-control overrides) is published as a pointer that is
  never freed, like `g_cfg` in `input_core.c`. Init sets it before the
  window loop starts, and the menu's rows set it live.
- **Lifecycle.** `SDL_EVENT_FINGER_CANCELED`, `SDL_EVENT_WILL_ENTER_BACKGROUND`
  (through `xbox_HostSuspend`'s watch), focus loss and any hide release
  every finger and publish the neutral pad.

## Decision 3: the controls, the layout format and the default layout

Controls use the `[input.bindings]` names where one exists:

`left_stick`, `right_stick`, `dpad`, `face` (a cluster holding `a`, `b`,
`x`, `y`), `black`, `white`, `left_trigger`, `right_trigger`, `back`,
`start`, `left_thumb`, `right_thumb`, `menu`.

- **Coordinates.** A control's centre is `(x, y)` normalised to the safe
  area: `0,0` is its top left and `1,1` its bottom right. Its size is a
  diameter (or the cluster's side) in points. A point is SDL's window
  coordinate: a UIKit point on iOS, which is about the same physical size
  on an iPhone and an iPad. That keeps a thumb-sized stick thumb-sized on
  both. Sizes are multiplied by `touch.scale`, and then clamped to at most
  0.45 of the safe area's shorter side. The centre is then clamped so the
  whole control stays inside the safe area.
- **Clusters.** The face buttons and the D-pad are single controls, so
  their inner spacing does not stretch with the aspect ratio. A, B, X and Y
  sit at the four points of a diamond inside `face`, each 0.38 of its side.
  Any one of them can be hidden. Black and White are separate controls, as
  on the Duke.
- **Format** (`[touch]` table, TOML subset):

  ```toml
  [touch]
  controls = "auto"            # auto | on | off
  opacity = 0.5                # 0.1 .. 1.0, idle controls
  scale = 1.0                  # 0.5 .. 2.0, every size
  hide = ["black", "white"]    # controls (or a, b, x, y) left out
  layout.left_stick = [0.12, 0.58]        # move: x, y
  layout.face = [0.88, 0.50, 190]         # move and resize: x, y, size in points
  ```

  If a game's `config.default.toml` sets a `layout.<control>`, the player's
  `config.toml` replaces that one entry and nothing else. Unknown control
  names, values outside 0..1, sizes outside 24..400, and arrays that are
  not two or three numbers are each refused with a `[TOUCH] config error:`
  line naming the file and line, and the default stays in force
  (`enhance_cfg_mark_read_prefix("touch.layout.")` keeps the unused-key
  report quiet).
- **Default layout** (landscape; the numbers are a starting point that the
  device tests tune, and the ctest checks them, see Decision 10):

  | Control | x | y | size (pt) |
  |---|---|---|---|
  | `left_trigger` | 0.06 | 0.12 | 70 |
  | `black` | 0.18 | 0.12 | 56 |
  | `left_stick` | 0.12 | 0.58 | 150 |
  | `dpad` | 0.30 | 0.80 | 120 |
  | `left_thumb` | 0.05 | 0.90 | 48 |
  | `back` | 0.42 | 0.08 | 48 |
  | `menu` | 0.50 | 0.08 | 44 |
  | `start` | 0.58 | 0.08 | 48 |
  | `right_trigger` | 0.94 | 0.12 | 70 |
  | `white` | 0.82 | 0.12 | 56 |
  | `face` | 0.88 | 0.50 | 170 |
  | `right_stick` | 0.70 | 0.80 | 120 |
  | `right_thumb` | 0.95 | 0.90 | 48 |

  On the iPhone 17 Pro in landscape (safe area about 750 x 381 pt), the
  side clusters fall mostly over the pillarbox bars of the 4:3 frame. On
  the iPad Pro 13" (about 1376 x 1012 pt, 4:3) there are no bars, and the
  controls sit over the game's edges. That is the "where possible" in the
  user's decision.
- **Pillarbox.** The safe area is the reference, not the game frame. No
  rule pulls controls toward the bars. A game or player who wants them in
  the bars moves them with `layout.*`.

## Decision 4: into the input core as slot 0

- `touch.h` exports, for `input_core.c` only:
  - `int xbox_TouchLive(DWORD slot)`: one relaxed load; 1 only for slot 0
    while the controls are shown.
  - `int xbox_TouchRead(InputRaw *raw, DWORD *packet)`: the copy under the
    lock.
- `probe(port)`: if the backend answers `ERROR_DEVICE_NOT_CONNECTED` and
  `xbox_TouchLive(port)`, the raw read is the touch pad's and the slot
  counts as connected. The pad map, inversion, deadzones and
  `input.pad_square_*` then apply, as for any host pad. A real pad on
  slot 0 always wins. That cannot overlap with the touch pad anyway,
  because a pad open hides the controls.
- `due(port)` is also true while `xbox_TouchLive(port)`. Otherwise the
  1 s probe backoff would delay the controls' first press. When the
  controls come back after a pad leaves, the state machine sets
  `g_last_probe[0] = 0` through `xbox_InputTouchChanged()`, so
  `xbox_InputIsConnected(0)` reports the new state at its next call.
- `xbox_input_backend_read_host(0)` does the same substitution, so the flip
  tick sees the touch pad: the menu step and actions such as
  `back+left_thumb@400` work by touch too.
- `extra` stays 0. The touch pad has no Guide and no paddles. The menu
  button goes through its own callback (Decision 7).
- The Duke state built from the fingers goes to raw through
  `xbox_PadRawFromGamepad`, so the identity map gives the title exactly
  that state. A player's `[input.pad]` remap applies to the touch pad as it
  does to a physical pad, which is the user's "exactly like a physical
  pad".
- Stock cost: `live` is never set when `touch.controls` is off. Each
  `probe` and `due` then pays one relaxed load. `xbox_InputSetBackend`
  (tests) leaves it alone.

## Decision 5: fingers, hit tests and the stick

- **Device filter.** Only `SDL_TOUCH_DEVICE_DIRECT` touch IDs count. A Mac
  trackpad's indirect touches are ignored. The finger table holds 10
  `SDL_FingerID`s; an eleventh finger is ignored until one lifts.
- **Coordinates.** `tfinger.x * window_w_pt`, `tfinger.y * window_h_pt`
  gives points. Points times `SDL_GetWindowPixelDensity` gives window
  pixels, and `nv2a_overlay_to_output` maps them to the overlay's output
  pixels (the identity unless `present.surface=internal`). Hit tests run
  in points, against the layout resolved in points, so the ctest needs no
  density.
- **Capture.** On finger down, the control whose hit zone holds the point
  takes the finger. A hit zone is the drawn circle times 1.25 (sticks 1.5).
  Where zones overlap, the nearest centre in units of its radius wins. A
  finger keeps its control until it lifts. One exception: a finger on a
  face button, Black or White that slides onto another button of those
  moves to it (A to B), and never onto a stick or the D-pad. A finger down
  outside every zone does nothing.
- **Sticks (fixed centre).** The deflection is (finger − centre) / (0.85 ×
  radius), so full travel needs no reach to the rim. It is clamped to the
  unit circle, a radial deadzone of 0.08 is applied with the rest
  rescaled, and it is scaled to ±32767 with Y up. Several fingers can drive
  both sticks and buttons at once.
- **D-pad.** Eight sectors of 45° around the centre. A dead centre of 0.25
  of the radius presses nothing. Diagonals press two directions. Sliding
  the finger changes the direction live.
- **Triggers.** A press gives full travel (255). LT and RT are drawn as
  pills.
- **L3/R3.** These are the small `left_thumb` and `right_thumb` buttons.
  A stick has no click gesture.

## Decision 6: show, hide and the banner

`touch.c` holds a pure machine, `xbox_touch_vis_step(state, inputs,
now_ms)`. Its inputs (`struct xbox_touch_inputs`) are filled by
`fb_present_sdl.c` each pass:

- `polled`: `xbox_InputSdlFirstReadMs() != 0`;
- `pads`: `xbox_InputSdlPadsOpen()`;
- `kbd_used`: `xbox_InputKeyboardOn() && SDL_HasKeyboard() && key_seen`;
- `key_down`: a key went down this pass;
- `finger_down`: a direct finger went down this pass;
- `menu_open`: `nv2a_overlay_visible() & (1u << NV2A_OVL_MENU)`;
- `test`: `RECOMP_DEBUG=touch_test`.

| State | Shown | Slot 0 live | Enters when |
|---|---|---|---|
| `OFF` | banner rule as today | no | the feature is off or the overlay is not armed |
| `WAIT` | nothing | no | start, until `polled` plus a 1000 ms grace, so that pads already plugged in at launch can enumerate |
| `SHOWN` | controls | yes | after the wait, or from a hidden state, with no pad and no keyboard in use |
| `HIDDEN_PAD` | nothing | no | `pads > 0`, from any state, on the same pass |
| `HIDDEN_KEY` | nothing | no | `key_down` with the keyboard on |
| `MENU` | nothing (the TOUCH layer is hidden) | no; fingers go to the pointer | `menu_open` while `SHOWN` |

- `HIDDEN_PAD` goes to `SHOWN` on the pass where `pads` drops to 0 (no
  grace: the player needs control now), or to `HIDDEN_KEY` if the keyboard
  is in use.
- `HIDDEN_KEY` goes to `SHOWN` on a `finger_down` (the player put the
  keyboard away) or when `SDL_HasKeyboard()` turns false. Either clears
  `key_seen`. The finger steps the machine as it goes down, with the last
  pass's other inputs, so it also plays the control it landed on: a tap on
  a stick is a stick move, not only the controls coming back.
- `MENU` goes back to `SHOWN` when the menu closes. A pad or key in the
  menu wins as in any other state.
- The menu's pointer is routed by `menu_open`, not by the state (D7):
  outside `OFF`, an open menu takes the first finger in `MENU` and in
  `WAIT`, `HIDDEN_PAD` and `HIDDEN_KEY` alike. A pointer finger still
  held when the menu closes is let go.
- A safe-area change (a rotation) with a finger held on a control lets
  every finger go, so a stick does not jump to the new centre's offset.
- With `test` set, `pads` and `kbd_used` read as 0.
- Every hide releases all fingers and publishes the neutral pad before
  `live` drops, so no press stays held.
- Every transition logs one line: `[TOUCH] shown (no pad, no keyboard in
  use)`, `[TOUCH] hidden: a pad connected`, `[TOUCH] hidden: a keyboard
  key`, `[TOUCH] menu: touches drive the pointer`. These replace the
  banner's `[INPUT] notice` lines while the feature is on.
- The banner (`controller_notice`, iOS) runs only in `OFF`. It is kept
  as it is, rules included, so `touch.controls = "off"` and a build without
  `XBOXRECOMP_ENHANCE` behave exactly as today. On other hosts `OFF` has no
  banner, as now.
- The inputs above come from what `controller_notice` reads today. Their
  gathering moves out of its `TARGET_OS_IPHONE` block into a host-neutral
  helper, so that Linux (`touch_test`, the Deck's screen) and later Android
  run the same machine.

## Decision 7: the menu control and touches in the menu

- The `menu` button acts on lift, not on press. That way the menu, which
  opens on its next step, never sees the same finger as a pointer press.
  The lift calls the callback installed with `xbox_TouchSetMenuFn`.
  `enhance_touch.c` installs one that calls the new
  `enhance_actions_request_menu()`. That function is the `menu.open`
  branch of `toolkit_fire`, factored out: it sets the request when the menu
  hook is armed, and otherwise toasts "Menu is off (menu.enabled)". It logs
  `[ACTION] menu.open via touch`.
- While the menu is open and the state is not `OFF`, the first finger is
  the menu's pointer, through
  the same `xbox_InputPointerSdl*` calls `mouse_sdl.c` makes. The window
  thread is already the pointer's one writer.
  - Moving a finger moves the pointer.
  - A lift within 12 pt of where the finger went down is a click: press
    and release at the lift point. `pointer.h` keeps a press and release
    that land between two takes.
  - A vertical drag past 12 pt becomes wheel steps, one per 40 pt
    (`xbox_InputPointerWheel`), and sends no click. That scrolls the rows
    and the detail pane, as the wheel does.
  - Other fingers are ignored.
  - The menu's own header buttons (close, size, `?`), its footer and the
    on-screen keyboard are all reachable this way.
  This holds while the controls are hidden by a pad or a key too: the
  player opened the menu with Guide+A or F10 and taps a row, as SDL's
  synthesised taps let them before the feature.
- `SDL_HINT_TOUCH_MOUSE_EVENTS=0` follows the machine, not the config: set
  while the state is out of `OFF`, put back to SDL's default when it
  returns there. The pointer then sees only what `touch_sdl.c` sends, and
  taps are never fed twice. With the feature off, on a host with no touch
  screen, or with the TOUCH layer not armed, the state stays `OFF` and the
  hint is never touched (or is reset), so the menu keeps today's
  synthesised taps on iOS, as D6 promises for `OFF`.
- `menu` cannot be hidden (`touch.hide = ["menu"]` is refused with a
  `[TOUCH] config error:` line): with no pad and no keyboard it is the
  one discoverable way into the menu; Back+L3 held 0.4 s is the other.

## Decision 8: drawing

- **Layer.** `NV2A_OVL_TOUCH` goes between `PADREC` and `TOAST` in
  `enum nv2a_overlay_layer`. Toasts and the menu draw over the controls,
  and the stats strip under them. The later layers' numbers move by one.
  The presenters index by enum and `NV2A_OVL_COUNT` only. Room: 4096
  vertices and 64 commands. Name: "touch".
- **Arming.** `enhance_touch.c` arms the layer at init when
  `touch.controls` resolves on. Arming bakes the atlas (the input face for
  glyphs). Otherwise the layer is never armed, and nothing is allocated.
- **Writer.** The main thread is the writer. It composes when
  `xbox_TouchSdlSync` says the snapshot moved: shown or hidden, the pressed
  set, a knob position (quantised to 1/64 of the radius, so a still finger
  does not republish), the safe area or placement, the opacity or scale,
  or `nv2a_overlay_atlas_gen()`. The publish moves `nv2a_overlay_poll`'s
  value, so the SDL and Metal loop redraws. On the dxvk-native D3D11 path
  (`s_swap_win`), the backend's present picks the layer up at its next
  present.
- **Snapshot** (`struct nv2a_ovl_touch`, in `nv2a_overlay.h`): a count,
  plus per control its kind (round button, pill, stick, D-pad, cluster
  button), centre and radius in output pixels, the glyph source
  (`InputSource` or `NV2A_OVL_SRC_*`; the menu uses an icon), pressed bits
  and the knob offset. It also carries the opacity.
- **Look.** These use the theme tokens and `nv2a_ovl_ui_rrect`:
  - A button is a filled circle of the theme's panel colour at `opacity ×
    0.6`, with a 2 px ring at `opacity`, and its glyph from
    `nv2a_ovl_glyph_src(XBOX_PAD_FAMILY_XBOX, src)` in white at `opacity`.
    The touch pad is an Xbox pad, whatever `input.glyphs` says.
  - Black and White are pills filled black and white, with the label in
    the opposite colour.
  - A stick is a ring and a knob of 0.45 × its size at the deflection.
  - The D-pad is a cross of four rounded arms, and each pressed arm lights.
  - **Pressed:** the fill turns to the theme's accent, and the alpha rises
    to `min(1, opacity + 0.35)`.
  - The menu button is the sliders icon.
- **Backends.** Metal, D3D11 and the SDL renderer already draw every
  visible layer's list as premultiplied textured triangles, so they agree
  by construction. The CPU rasteriser has no overlay. The CPU reference
  raster in `tests/overlay` draws the list for the checksum.

## Decision 9: config keys, defaults per host, environment

| Key | Type | Values | Default | Env |
|---|---|---|---|---|
| `touch.controls` | string | `"auto"`, `"on"`, `"off"`. `auto` is on for `TARGET_OS_IPHONE` and `__ANDROID__`, off elsewhere. `on` elsewhere still needs a direct touch screen (or `touch_test`) | `"auto"` | `RECOMP_TOUCH_CONTROLS` |
| `touch.opacity` | number | `0.1` .. `1.0` (clamped, with a line): alpha of idle controls | `0.5` | `RECOMP_TOUCH_OPACITY` |
| `touch.scale` | number | `0.5` .. `2.0` (clamped): every control's size | `1.0` | `RECOMP_TOUCH_SCALE` |
| `touch.hide` | array of strings | control names (Decision 3) except `menu`, plus `a`, `b`, `x`, `y` | `[]` | none |
| `touch.layout.<control>` | array | `[x, y]` or `[x, y, size]` (Decision 3) | the default layout | none |

- New `recomp_env` rows: `TOUCH_CONTROLS`, `TOUCH_OPACITY` and
  `TOUCH_SCALE` (CONFIG tier, enhance keys); `TOUCH_TEST` (DEBUG,
  `touch_test`); `TOUCH` (TRACE, `touch`: every capture, lift and
  transition, and the published state on change). Each gets a row in cat
  `docs/env.md`. The keys get a "Touch controls" section in
  `docs/runtime/config.md` next to "Input", plus rows in its key table.
- Menu, Controls page: "Touch controls" (auto/on/off), "Touch opacity" and
  "Touch size". They are live: the configuration pointer is republished,
  and the controls show with the new values when the menu closes.
- A build without `XBOXRECOMP_ENHANCE` has no `touch.*` keys and no
  overlay. `fb_present_sdl.c` compiles the feed under
  `XBOXRECOMP_ENHANCE` only, so the state stays `OFF` and the iOS banner
  shows as today. `touch.c` still builds everywhere, for its ctest and for
  Android.
- `RECOMP_CONFIG=none` reads no file, so the defaults apply. iOS then shows
  the controls, and every other host stays stock. Goldens run on macOS,
  Linux and Windows, so they are unaffected.

## Decision 10: what runs where

- **iOS.** On by default, fed by SDL finger events, drawn on Metal.
  `SDL_HINT_IOS_HIDE_HOME_INDICATOR` stays at SDL's fullscreen default
  (`2`), so a thumb near the bottom edge needs two swipes to go home. Task
  4.4 checks the window really is fullscreen, and sets the hint only if it
  is not. SDL's UIKit view must have `multipleTouchEnabled`. The device
  test checks this, and if needed `ios_notice.m` gets a small
  `xbox_IosTouchSetup(win)` that sets it.
- **macOS and Linux.** Off by default. Not one extra event handler runs:
  `xbox_TouchSdlEvent` returns on its first test of the configured flag.
  With `on` and `RECOMP_DEBUG=touch_test`, the mouse's left button is a
  finger, so the layout and the drawing can be checked on the Mac (Metal)
  and on the Deck's Linux build (D3D11 through dxvk-native, whose screen
  also gives real fingers).
- **Windows.** It compiles, `touch.controls` stays inert (no feed), and the
  layer is never armed. TASKS gets a follow-up for a `WM_POINTER` feed.
- **Android.** `__ANDROID__` makes `auto` on, and the SDL feed is the
  same. The tracker item checks it.

## Decision 11: tests

- **`tests/input_touch`** (new, links `xbox_input`):
  - **Layout.** The defaults resolve inside the safe area with no two
    controls' drawn circles overlapping. This is checked at four reference
    safe areas: iPad Pro 13" (1376 x 1012 pt), iPhone 17 Pro (750 x 381
    pt), a 4:3 window and a 16:9 window. Overrides apply: move, resize,
    hide, and the scale clamp. Each bad entry is refused with its message.
  - **Hit tests.** Zones and the nearest-centre tie-break. Capture holds
    when the finger leaves the zone. A slide from A to B moves the finger,
    and a slide from A onto the stick does not. A hidden control takes no
    finger.
  - **Stick math.** The deadzone, the clamp, full travel at 0.85 radius,
    the Y sign, diagonals, and two sticks plus a button held at once.
    D-pad sectors and the dead centre.
  - **State machine.** Every row and transition of Decision 6, the grace,
    `test`, and the release on hide (the neutral pad is published before
    `live` drops).
  - **Into the core.** A fake backend (as in `tests/pad_map`) with no pad:
    with the controls live, slot 0 is connected, `GetState` and
    `GetPadState` return the touch Duke state, and the packet moves per
    change. Hiding disconnects the slot. A backend pad on slot 0 wins.
    `IsConnected` follows within one call after `xbox_InputTouchChanged`.
    `read_host(0)` gives the touch raw. With the controls off, the stock
    path makes the same backend calls as before.
  - **Menu.** A lift on `menu` calls the callback once, and a press alone
    does not. In `MENU`, a tap gives one pointer press and release at the
    lift point, and a drag gives wheel steps and no press.
- **`tests/overlay`**: the TOUCH layer for a fixed snapshot (idle, one
  button pressed, the stick deflected), as a list checksum and a CPU
  reference raster checksum at 720 and 2160 lines. A disarmed layer
  allocates nothing.
- **`reset_statics`**: rows in `docs/reset-statics.md` for the new statics
  of `touch.c`, `touch_sdl.c`, `nv2a_overlay_touch.c` and
  `enhance_touch.c`, classed `keep` (host input and overlay state, like
  `keyboard.c` and `pointer.c`).
- **`enhance_menu`**: the three new rows exist on the Controls page and
  write their keys.

## Device test (by hand, the user)

Use a BLiNX 1 build from the feature branches, installed with the iPad
guide's steps. Do it on the iPad Pro M4 and on the iPhone 17 Pro, each
with no controller paired:

1. Launch the game. The banner never shows. The controls appear within
   about 1 s of the title's first pad read. The log has `[TOUCH] shown`.
2. Check placement on the screen. The controls clear the Dynamic Island,
   the camera housing and the home indicator, in both landscape
   orientations (rotate 180°). On the iPhone the side clusters sit mostly
   over the black bars.
3. Play from the title screen into a stage. Hold the left stick and press
   A or B at the same time. Move with the D-pad. Use both triggers, Black,
   White, Back, Start, L3 and R3 where the game uses them. Check pressed
   feedback on each control.
4. Tap the menu button: the menu opens and the controls hide. Change a
   value by tapping, scroll a long page by dragging, save, then close
   with the header's close button. The controls are back, and no button
   is held.
5. Connect a Bluetooth pad: the controls disappear on the same moment and
   the pad plays. Switch the pad off: the controls return at once.
6. With a keyboard attached (the iPad's Magic Keyboard), press a key: the
   controls hide. Touch the screen: they return.
7. Send the app to the background with a finger held on the stick, then
   bring it back: nothing is held.
8. Set `touch.controls = "off"` in `Documents/config/config.toml` and
   relaunch: the banner shows as before and touches do nothing in play.
9. Set `touch.hide = ["black", "white"]` and a `layout.face` override:
   both apply after a relaunch.

Hand-off: screenshots go to `runs/touch-controls/device/`, with the log
lines from `Documents/logs/` for each step.

## Risks

- A thumb resting on the stick's zone during a menu tap could press
  something. This is avoided because the controls hide while the menu is
  open.
- iOS can deliver `FINGER_CANCELED` when a system gesture starts (Control
  Centre from the top edge). Releasing on cancel keeps the pad consistent.
- The default sizes are a guess until the device tests have run. Tasks 6.x
  feed the tuned numbers back into the table and the ctest.
