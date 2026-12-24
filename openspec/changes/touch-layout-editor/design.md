## Context

This design was written against toolkit `posix-host/portability` at
`38d5f8fa`. That tip includes the touch controls (f3d3d06a), tilt steering
and the touch draw cache (da782882).

| Fact | Source |
|---|---|
| The model is pure (no SDL, overlay or clock). There is a fixed enum of 14 controls (`XBOX_TOUCH_LEFT_STICK` .. `XBOX_TOUCH_TILT_CENTRE`), plus the face buttons A, B, X and Y as extra hit targets (`XBOX_TOUCH_TARGETS` = 18). The default layout is the table `k_default[]` of x and y (0..1 of the safe area), a size in points and a kind | `src/input/touch.c:31-65`, `touch.h:42-55` |
| The config is `struct xbox_touch_config`, with `place[XBOX_TOUCH_COUNT]` (x, y, size, set) and a `hidden` bitmask. It is copied, published as a pointer that is never freed, and resolved again when the pointer moves | `touch.h:60-73`, `touch.c:448-470` |
| Resolution: the size is multiplied by `touch.scale`, held to 24..400 pt by the parser and to 0.45 of the safe area's shorter side, and the centre is held so the whole control stays inside the safe area. FACE places A, B, X and Y on a diamond (0.38 of its side, offset 0.31) | `touch.c:206-262` |
| Hit test: the drawn circle times 1.25 (a stick's times 1.5), and the nearest centre in units of zone radius wins. A finger keeps its target. A face button, Black or White slides to another of those | `touch.c:264-288`, `:633-735` |
| Fingers to pad: one switch on the target builds a Duke state, then `xbox_PadRawFromGamepad`, then the published `InputRaw` under a spin lock. The lifts of `menu` and `tilt_centre` call callbacks | `touch.c:510-578`, `:737-781` |
| Visibility machine: OFF, WAIT, SHOWN, HIDDEN_PAD, HIDDEN_KEY, MENU. Slot 0 is live only in SHOWN. While the menu is open the first finger is the menu's pointer | `touch.c:791-956` |
| Config keys: `touch.controls`, `.opacity`, `.scale`, `.hide`, and `.layout.<control>` = `[x, y]` or `[x, y, size]`. For each key the highest file with a good entry wins. Refusals log `[TOUCH] config error:` | `src/enhance/enhance_touch.c:53-160` |
| Auto Modellista ships a racing layout as `[touch] hide = [...]` and `layout.* = [...]` in its `packaging/config.default.toml` | AM `android/am`, `tilt/am`, lines 139-159 |
| Drawing: the window thread fills `xbox_touch_snapshot` (points), `touch_compose` maps it to `nv2a_ovl_touch` (output pixels), and `nv2a_overlay_touch_draw` builds the list from cached pieces. Each piece is keyed by its item's fields, and an unchanged snapshot publishes nothing. `NV2A_OVL_TOUCH_MAX` = 20 items. A piece keeps a label of up to 16 bytes. The layer has room for 16384 vertices and 4 commands, with 16-bit indices | `src/video/fb_present_sdl.c:985-1098`; `src/kernel/nv2a_overlay.h:310-348`; `nv2a_overlay_touch.c:380-420`; `nv2a_overlay.c:26-38` |
| Item looks: BUTTON (a circle and a glyph), PILL (half height 0.62 r, a glyph or a word), STICK, DPAD. Each is a fill and a ring from the theme's surface and accent | `nv2a_overlay_touch.c:286-380` |
| The menu: one state machine (`ST_CLOSED`, `ST_OPEN`, `ST_CLOSING`) stepped from the title's poll or the flip tick under the menu-step lock. While it is not closed the title reads a neutral pad with a frozen packet (`neutral()`). The game is never paused: there is no pause hook | `src/enhance/enhance_menu.c:1549`, `:11189-11300`; `enhance_menu.h:8-10` |
| Controls page: the action groups (Toolkit, Game, one per mod) as `R_BIND` rows, then Sticks, then Touch (`touch.controls`, `.opacity`, `.scale`; only when `xbox_TouchOffered()`), then Tilt steering. `s_joy_key` makes a sub-view of the page | `enhance_menu.c:2660-2692`, `:3858-3915` |
| Text entry: `name_begin` / `name_end` (`R_NAME` rows). It quiets the actions, places the host IME and system keyboard with `xbox_InputTextBegin` (SDL text input), and opens the menu's on-screen keyboard for a pad, or when no keyboard has been used | `enhance_menu.c:2812-2850`; `src/input/text_input.h:42` |
| Named files that already work the same way: shader profiles in `<root>/config/shader-profiles/<slug>.toml`, with `shader_profile_slug`, `_slug_ok`, `_name_ok`, `_slug_free`, list, rename and delete. The menu has Save as new, Rename, Duplicate and Delete rows, and `enhance_cfg_user_dir` | `src/enhance/shader_profile.h`; `enhance_menu.c:3149-3170`; `enhance_cfg.h:158-162` |
| Writers: `enhance_cfg_patch` (the only writer of a user config file; NULL removes a key), and `fb_write_atomic` (write to a temporary file, sync, rename) | `enhance_cfg.h:145-156`; `src/enhance/file_browser.h:200-211` |
| TOML subset: arrays of scalars and dotted keys. `[[name]]` arrays of tables only through `recomp_cfg_load_string_aot`, read as `name.N.key` | `src/enhance/recomp_cfg.h:1-60`, `recomp_cfg.c:640-660` |
| Actions: up to 64 registered actions, each with a `pressed` count and a `down` flag that the binding step sets. `toolkit_fire` runs the toolkit's own (`menu.open`, `overlay.stats`, `padrec.*`). Mods register with `api->action_register` | `src/enhance/enhance_actions.h`; `enhance_actions.c:289-330`, `:678-686`, `:1242-1254`; `mod.c:243` |

## Goals and non-goals

- **Goals.** A player on a phone or a tablet can:
  - move, resize, add, duplicate and remove touch controls on the screen;
  - save the result as a named layout, and keep several layouts per game;
  - load a layout, rename it, delete it, or go back to the game's default.

  The same editor runs with a mouse on the Mac under `touch_test`. A game
  that changes nothing, and a player who never opens the editor, see
  exactly today's controls.
- **Non-goals.** Import and export of layout files (this needs the
  overlay rework's file picker; follow-up). A portrait layout. Undo
  beyond Cancel and Reset. A per-control opacity, label or colour.
  Pausing the guest (D9). A Windows touch feed (still the touch-controls
  follow-up).

## D1 Files and libraries

| File | Library | Holds |
|---|---|---|
| `src/input/touch_layout.h`, `.c` (new) | `xbox_input` | The layout model: `struct xbox_touch_layout_def` and its operations (add, remove, move, resize, quantise, compare, clamp), the built-in default list, the legacy-key migration, and the resolution of a def against a safe area. Pure, like `touch.c`. |
| `src/input/touch_edit.h`, `.c` (new) | `xbox_input` | The editor: its state machine, gestures, toolbar, hit tests for handles, the command ring from the menu thread and the result slot to it, and the edit part of the snapshot. Pure, so it takes `now_ms` and synthetic fingers. |
| `src/input/touch.c`, `.h` | `xbox_input` | Plays a resolved def instead of the fixed table: targets become item indices, duplicates and action buttons are played, and the vis state `EDIT` is added. Fingers go to `touch_edit.c` while editing. |
| `src/input/touch_sdl.c` | `xbox_input` | While editing, the mouse (left drag, wheel) is a finger for the editor, on every host, with or without `touch_test`. |
| `src/kernel/nv2a_overlay.h`, `nv2a_overlay_touch.c`, `nv2a_overlay.c` | `xbox_kernel` | New item kinds and fields for the editor's chrome. The item cap and the layer's room grow. |
| `src/video/fb_present_sdl.c` | `xbox_video` | `touch_face` and `touch_compose` take the item's input, label and edit fields. |
| `src/enhance/enhance_touch_layout.h`, `.c` (new) | `xbox_enhance` | The layout file: parse, serialise and save, and the folder (`touch-layouts/`: list, rename, delete, the free name). |
| `src/enhance/enhance_touch.c`, `.h` | `xbox_enhance` | Reads `touch.active_layout`, builds the Default and the in-force def (with the migration), and bridges action buttons to the actions layer. Drives the editor from the menu thread: begin, commands, results, save. |
| `src/enhance/enhance_actions.c`, `.h` | `xbox_enhance` | `enhance_action_touch(id, down)` and `enhance_action_offered(id)` (D7). |
| `src/enhance/enhance_menu.c` | `xbox_enhance` | The Touch group's new rows, the state `ST_TOUCH_EDIT`, the Add and Layouts views, and the name editor's two new uses. |

`touch.c` keeps the threading of the touch-controls change. The window
thread is the one writer of the fingers, the editor, the snapshot and the
TOUCH layer. The menu thread writes config files and talks to the editor
only through the ring and the result slot (D6).

## D2 The layout model

```c
enum xbox_touch_input {          /* what a control plays */
    XBOX_TOUCH_IN_LEFT_STICK, XBOX_TOUCH_IN_RIGHT_STICK, XBOX_TOUCH_IN_DPAD,
    XBOX_TOUCH_IN_FACE,          /* the A B X Y diamond */
    XBOX_TOUCH_IN_A, XBOX_TOUCH_IN_B, XBOX_TOUCH_IN_X, XBOX_TOUCH_IN_Y,
    XBOX_TOUCH_IN_BLACK, XBOX_TOUCH_IN_WHITE,
    XBOX_TOUCH_IN_LEFT_TRIGGER, XBOX_TOUCH_IN_RIGHT_TRIGGER,
    XBOX_TOUCH_IN_BACK, XBOX_TOUCH_IN_START,
    XBOX_TOUCH_IN_LEFT_THUMB, XBOX_TOUCH_IN_RIGHT_THUMB,
    XBOX_TOUCH_IN_MENU, XBOX_TOUCH_IN_TILT_CENTRE,
    XBOX_TOUCH_IN_ACTION,        /* a host action, by name */
    XBOX_TOUCH_IN_COUNT
};
#define XBOX_TOUCH_CTL_MAX    32   /* controls in a layout */
#define XBOX_TOUCH_ITEMS_MAX  48   /* drawn items: a FACE counts its shown buttons */
#define XBOX_TOUCH_ACTION_LEN 48   /* ENHANCE_ACTION_TEXT */
#define XBOX_TOUCH_LABEL_LEN  16

struct xbox_touch_ctl {
    uint8_t input;                 /* XBOX_TOUCH_IN_* */
    uint8_t face;                  /* FACE: bit 0 A, 1 B, 2 X, 3 Y shown; else 0 */
    float x, y;                    /* centre, 0..1 of the safe area */
    float size;                    /* points, before touch.scale; 24..400 */
    char action[XBOX_TOUCH_ACTION_LEN];  /* ACTION: "<owner>.<verb>" */
    char label[XBOX_TOUCH_LABEL_LEN];    /* ACTION: drawn word, filled at load */
};
struct xbox_touch_layout_def {
    int n;
    struct xbox_touch_ctl c[XBOX_TOUCH_CTL_MAX];   /* draw order: later on top */
};
```

- **Names.** The input names stay the `[input.bindings]` and old
  `touch.layout.*` names: `left_stick` .. `tilt_centre`, plus `a`, `b`,
  `x`, `y` and `action`. The file and the migration use them.
  `xbox_TouchTargetName` and `_FromName` keep their meaning for the
  legacy keys.
- **Kinds** come from the input: sticks STICK, D-pad DPAD, FACE CLUSTER,
  triggers, Black, White, Centre and actions PILL, everything else
  BUTTON. A single A, B, X or Y is a round BUTTON with its glyph. Its
  default size is 0.38 of the default face cluster's size (65 pt).
- **Default sizes for Add** are the input's size in the built-in table.
  A single face button gets 65 pt and an action 56 pt.
- **Quantised.** Every operation stores x and y rounded to 1/1000, and
  the size rounded to a whole point. The serialiser writes those values
  exactly, so a save then a load gives the same bytes. "Unsaved" is
  `xbox_TouchLayoutEqual(a, b)` (field by field, labels ignored).
- **Operations** (all pure, all clamp, each returns the control's index or
  -1):
  - `Add(def, input, action, x, y)` appends. It fails when the def holds
    `XBOX_TOUCH_CTL_MAX` controls, or when the drawn items would pass
    `XBOX_TOUCH_ITEMS_MAX`. It is placed at (x, y), normally the safe
    area's centre.
  - `Remove(def, i)` refuses only to remove the last control whose input
    is `menu` (D8).
  - `Move(def, i, x, y, area)` keeps the whole resolved control inside
    the area, then stores the clamped centre as 0..1.
  - `Resize(def, i, size, area)` clamps to 24..400 pt, and to at most
    0.45 of the area's shorter side divided by `touch.scale`, so the
    resolved size never clamps a second time. The centre is then held
    inside the area as in Move.
  - `SetFace(def, i, mask)`: a FACE needs at least one button. Clearing
    the last one removes the cluster.
- **Built-in default list.** It is `k_default[]` in enum order with `face
  = 0xF`. With no override this resolves to exactly the items, places
  and sizes of today (a ctest pins this against the current numbers at
  the four reference safe areas).
- **Resolution.** `xbox_TouchLayoutResolve(cfg, def, area, out)` gives
  `out->it[]`, up to `XBOX_TOUCH_ITEMS_MAX` items. Each item holds its
  control index, its input (a FACE expands into its shown A, B, X and Y
  items, laid out as today), kind, centre, radius and shown flag.
  - A `tilt_centre` is not shown while tilt is off.
  - An `action` whose name this run does not have is not shown. It is
    kept in the def, so a save writes it back.
  - The CLUSTER item itself is kept, not shown and never hit during play.
    It is hit as one control while editing.
- **Hit testing** keeps today's rule (zone 1.25, sticks 1.5, the nearest
  centre in zone units) over the items. A finger's target becomes an
  item index.
- **Duplicates.**
  - Buttons OR together.
  - The D-pad ORs its directions.
  - Two fingers on two copies of one stick: the finger that went down
    last drives it, and the other is ignored for that stick until the
    driving finger lifts. This is the tilt arbiter's last-input-wins
    rule, and it never sums past the gate.
  - `XBOX_TOUCH_SRC_LEFT` and `_RIGHT` are set when any copy is held.
  - A finger on a duplicate face button slides only between the items of
    its own cluster, or between single face, Black and White buttons
    (today's slide rule over item indices).
- **The config** carries the def: `struct xbox_touch_config` loses
  `place[]` and `hidden` and gains `struct xbox_touch_layout_def layout`.
  That is about 2.6 KB, copied on each publish. The publishes still leak
  their copy (one per menu change or save), as today.

## D3 Where layouts live, and the migration

- **Default** (read-only, listed first as "Default"). It is the built-in
  list with the game's `touch.layout.*` and `touch.hide` from
  `config.default.toml` applied (file 2 of `enhance_cfg_file`). This is
  Auto Modellista's racing pad, and the plain pad for every other game.
  "Reset" in the editor and "the game's default" mean this.
- **Legacy edits.** `touch.layout.*` or `touch.hide` in a user file (the
  title file or `config.toml`) are applied over Default exactly as today
  (the highest good entry wins, refusals logged). If one of them is set
  and `touch.active_layout` is not, the layout in force is that result.
  It is listed as "Custom (config.toml)". It can be loaded, edited and
  saved as a new layout, but not renamed or deleted (it is keys, not a
  file).
- **Saved layouts.** One file each, `<user dir>/touch-layouts/<slug>.toml`,
  where `<user dir>` comes from `enhance_cfg_user_dir()`: the per-game
  `<root>/config`, beside `config.toml`. The slug and name rules are the
  shader profiles' (`shader_profile_slug`, `_name_ok`, `_slug_free`; names
  up to 48 bytes of UTF-8). At most 64 are listed, sorted by name.
- **Active.** `touch.active_layout = "<slug>"` in the user file, read
  through `enhance_cfg_string` with its env bind `RECOMP_TOUCH_LAYOUT`.
  Absent or `""` means Default, or Custom when legacy keys are set. A slug
  with no file logs `[TOUCH] layout '<slug>' not found: the default
  layout`. The key stays, so a restored file comes back.
  - The value is written only through
    `enhance_cfg_patch(enhance_cfg_user_path(), ...)`, on the menu
    thread, at the moment of the Load, Done or Save-as. It is not a menu
    slot, so the menu's Save and its unsaved count never see it, like a
    profile's Delete, which acts at once.
  - Choosing Default removes the key. This follows the "differences only"
    rule.
  - When the env forces the key, Load is greyed: "Set by
    RECOMP_TOUCH_LAYOUT".
- **Migration.** Saving a def that came from Custom (Done, or Save as new
  while Custom is in force) writes the new file. Then one
  `enhance_cfg_patch` on the user file that held the keys sets
  `touch.active_layout` and removes every `touch.layout.*` and
  `touch.hide` key in it. The log says `[TOUCH] migrated <n>
  touch.layout/hide keys from <file> into layout '<name>'`. If the file
  write fails, the keys stay. Keys in both user files are migrated with
  one patch per file.
- **With a saved layout active**, legacy keys in a user file are ignored
  with one line: `[TOUCH] touch.layout.* in <file> ignored: layout
  '<slug>' is active`. They are not migrated, so nothing is lost.
- **`RECOMP_CONFIG=none`.** There is no folder: the Layouts view says
  "Layouts need a config folder", and Done applies the edit for this run
  only, with the toast "Not saved: no config folder".
- **A saved layout is a full list**, not a diff, so an update to the
  game's Default never moves a player's saved controls.

## D4 The file

```toml
# Touch layout, written by the in-game editor. Positions are 0..1 of the
# screen's safe area, sizes in points (docs/runtime/config.md).
version = 1
name = "Racing thumbs"

[[control]]
input = "left_stick"
at = [0.14, 0.6]
size = 170

[[control]]
input = "face"
at = [0.87, 0.35]
size = 140
buttons = ["a", "b", "x"]        # face only; all four when absent

[[control]]
input = "action"
action = "freecam.toggle"
at = [0.5, 0.2]
size = 56
```

- It is parsed with `recomp_cfg_load_string_aot`, so it reads as
  `control.N.input` and so on. It is written whole by the serialiser
  through `fb_write_atomic`. The editor owns the file, so unknown keys and
  comments are not kept, and the file says so in its header.
- **Refusals.** A control with an unknown input, a bad `at`, a size out
  of 24..400, or `action` on a non-action is skipped with
  `[TOUCH] <file>:<line>: ...`. The rest still loads.
  - A file that does not parse is listed as broken and never written.
  - A `version` above 1 is listed as newer and is loaded as far as it
    reads, but never written (the shader profiles' rule).
  - Past 32 controls the first 32 are taken, with one line.
  - A file whose controls all fail is listed as broken.
- **Actions** keep the name, never the id. `label` is not in the file: it
  is filled from `enhance_action_label` at load, cut to 15 bytes at a word
  boundary.

## D5 The editor's machine (touch_edit.c)

The editor's states, held by the window thread:

| State | Shows | Fingers |
|---|---|---|
| `IDLE` | not editing | play as before |
| `EDIT` | controls, marks, toolbar, selection | gestures (below) |
| `CONFIRM` | the same, dimmed, plus the confirm bar "Discard your changes?" [Discard] [Keep editing] | only the bar's buttons |
| `AWAY` | nothing: the menu is open on the Add or Layouts view | the menu's pointer, as in vis `MENU` |

- **Working copy.** The editor holds `work` (the def being edited),
  `base` (the def as loaded, for "unsaved") and `deflt` (the game's
  Default, for Reset), plus the selected index (-1 for none), the
  gesture, and `grid` (session only, off at the first edit). The menu
  thread passes all three defs at begin (D6).
- **Gestures in EDIT.** A gesture starts on the first finger down. The
  hit order is: toolbar button, then the selected control's corner
  handle, then its Remove pill, then a control, then empty space. A
  control is hit as a whole (a FACE as one cluster). Among overlapping
  controls the selected one wins, then the nearest centre.
  - *Toolbar*: the button acts when the finger lifts inside it. A finger
    that leaves it does nothing.
  - *Control*: selects it. A drag past 6 pt moves it (`Move`, snapped to
    a 1/40 grid of the safe area on each axis while `grid` is on). A
    lift without a drag only selects.
  - *Corner handle*: it sits on the corner of the control's bounding
    square, at (+r, +r) from the centre, or at whichever corner is inside
    the safe area. It is drawn 10 pt in radius and hit at 22 pt (a 44 pt
    target). Dragging it sets `size = 2 × max(|dx|, |dy|)` from the
    centre (`Resize`, a multiple of 8 pt while `grid` is on). The centre
    stays put. A finger inside the selected control's drawn disc moves the
    control even where the handle's target reaches it: the handle is only
    r√2 from the centre, so on a control under about 60 pt its target
    would cover the body (review of 2026-12-07).
  - *Pinch*: a second finger down while the first holds a control (moving
    it or not) starts a pinch on that control. While it lasts,
    `size = size0 × d / d0` with d the distance between the fingers. The
    move stops. When either finger lifts, the pinch ends, and the other
    finger is ignored until it lifts.
  - *Remove pill*: removes the selected control on lift, and the
    selection becomes none. It is not drawn for the last `menu` control;
    the readout says "Menu (kept)" there.
  - *Empty space*: a lift with no drag clears the selection.
  - A third finger is ignored. A drag of empty space does nothing (no
    marquee).
- **Mouse.** The left button is a finger. The wheel over the selected
  control (or over any control, which it then selects) resizes it by
  ±4 pt a step (±8 with `grid`). There is no pinch.
- **Toolbar buttons**, in order: Done, Cancel, Reset, Add, Layouts, Grid
  (a toggle drawn on or off).
  - *Done*: if `work` equals `base`, the result is `CLOSE`. Otherwise it
    is `SAVE`, with a copy of `work`.
  - *Cancel*: if `work` equals `base`, the result is `CLOSE`. Otherwise
    the state goes to `CONFIRM`. There, Discard gives `CLOSE` and Keep
    editing goes back to `EDIT`.
  - *Reset*: `work = deflt` and the selection is cleared. There is no
    confirm: Cancel still brings `base` back.
  - *Add*: the result is `ADD`, and the state goes to `AWAY`.
  - *Layouts*: the result is `LAYOUTS` with a copy of `work`, and the
    state goes to `AWAY`.
- **Commands from the menu thread** (the ring, D6):
  - `ADD(input, action, label)` appends at the centre of the safe area,
    or at the first spot on a 1/8 grid of the area that no control
    covers, selects it and goes back to `EDIT`. When full: the toast
    "The layout is full (32 controls)".
  - `RESUME` goes back to `EDIT`, from `AWAY`, or after a failed save.
  - `REPLACE(def, base)` is a Load from Layouts. Both become the
    defaults' copies, and the selection is cleared.
  - `REBASE(base)`: after a save, `base = work`.
  - `CANCEL`: as the Cancel button (the menu's `menu.open` request, Esc,
    pad B, Android Back).
  - `DONE`: as Done (Enter, pad Start).
  - `REMOVE`: as the Remove pill (Delete or Backspace).
  - `NUDGE(dx, dy)`: the selected control by 1/200 of the area, or one
    grid step (arrow keys, the D-pad of a pad).
  - `END`: back to `IDLE`.
- **Rotation or a safe-area change** ends any gesture. The working copy
  is in 0..1, so it simply resolves again. The app going to the
  background ends the gesture and keeps the working copy.
- **The vis machine** (touch.c) gains `XBOX_TOUCH_VIS_EDIT`.
  - It enters EDIT from any state but OFF when the editor begins, and
    leaves when the editor ends, to SHOWN or to a hidden state as the
    inputs say.
  - In EDIT, pads and keys never leave the state, slot 0 is not live, and
    the neutral pad is published on entry, as on any hide.
  - With the menu open (AWAY) the first finger is the menu's pointer, as
    in MENU.
  - Log lines: `[TOUCH] editing the layout`, `[TOUCH] edit: done (saved
    '<name>')`, `edit: cancelled`, `edit: closed (no change)`.

## D6 Threads: the menu thread drives, the window thread edits

```
menu thread (title poll / flip tick, menu lock)       window thread (SDL loop)
----------------------------------------------        -----------------------
"Edit touch layout" row
  enhance_touch_edit_begin(): work, base, deflt ──► xbox_TouchEditBegin (request slot, seq)
  menu → ST_TOUCH_EDIT (layer hidden, neutral pad)     sync: takes the request, vis EDIT
                                                       fingers/mouse → touch_edit.c
keys / pad in ST_TOUCH_EDIT ── commands (ring) ────► touch_edit applies them each sync
                                ◄── result slot ───── Done/Cancel/Add/Layouts: {kind, def}
enhance_touch_edit_poll() each step:
  SAVE    → write file, patch config.toml, publish config,
            REBASE + END (or RESUME on a failed write, with the error toast)
  CLOSE   → END; menu → ST_CLOSING
  ADD     → menu opens on the Add view (ST_OPEN)
  LAYOUTS → menu opens on the Layouts view (ST_OPEN)
```

- **The request slot** (menu to window) holds three defs and a name,
  behind a sequence number. The menu writes it only while the editor is
  `IDLE`.
- **The command ring** is 16 entries, single producer and single
  consumer, with acquire and release indices. An ADD carries the input,
  the action name and the label. A REPLACE carries two defs in a side
  slot with its own sequence number (only one REPLACE can be pending,
  because the editor is `AWAY` until it is taken).
- **The result slot** (window to menu) holds the kind and a def. The
  window thread fills it only when it is empty, and the menu empties it
  when it takes it. While it is full, the toolbar ignores presses.
- **Pausing the title.** `ST_TOUCH_EDIT` is not `ST_CLOSED`, so the menu
  hook gives the title the neutral pad with a frozen packet, exactly as
  while the menu is open. The MENU layer is hidden (not drawn) in this
  state. `enhance_actions_quiet(1)` holds for the edit, so no binding
  fires.
  - The menu reads keys and the pad itself in this state and turns them
    into commands: Esc → CANCEL, Enter → DONE, Delete/Backspace → REMOVE,
    arrows → NUDGE; pad B → CANCEL, Start → DONE, D-pad → NUDGE.
  - A `menu.open` request (F10, Guide+A, the chord, Android Back) is
    CANCEL.
  - When the edit ends, the menu goes to `ST_CLOSING`, so a held press
    never reaches the game.
- **Add and Layouts views** are sub-views of the Controls page, like
  `s_joy_key`, so they are ordinary rows that the overlay menu rework can
  restyle with the rest.
  - Picking a row, or closing the view (B, the close button, `menu.open`),
    sends ADD or RESUME. The menu then returns to `ST_TOUCH_EDIT`
    without closing through `ST_CLOSING`.
  - The finger that tapped the row is the menu's pointer finger. When the
    menu hides, the touch side releases it (`xbox_TouchStep` already lets
    the pointer finger go), so its lift never lands in the editor.

## D7 Host actions as touch buttons

- **The palette.** The Add view lists every input of D2. The Centre
  button is listed only while `xbox_TiltOffered()`. Under them it lists
  the actions in the groups and order of the Controls page (Toolkit,
  Game, then each mod: `action_groups()`). `menu.open` is left out
  because the `menu` input is that button. A dormant action (its mod
  off) is listed as "(mod off)", and can be added but does nothing until
  its mod is on.
- **`enhance_action_touch(int id, int down)`**, any thread. On the edge
  to down it fires as a binding does: `pressed` counts one, the toolkit's
  own run through the same code as `toolkit_fire` (factored to take an
  action id), and the fired hook runs for a pad-fireable action, so a
  running record writes `!<name>`. It refuses a dormant or dropped id.
  While held it sets a `touch_down` bit that `enhance_action_down` ORs
  with the binding state. The release clears it.
  `enhance_action_offered(id)` answers the palette.
- **The bridge.** `touch.h` gains
  `xbox_TouchSetActionFn(void (*fn)(const char *name, int down))`.
  `enhance_touch.c` installs a function that maps the name to an id
  (`enhance_action_find`, cached per control at publish) and calls
  `enhance_action_touch`. The window thread calls it on press and on
  release, or on the release of every finger. The menu and Centre
  buttons keep their lift callbacks.
- An action button is a PILL with its label. It plays nothing into the
  Duke state.

## D8 What stays fixed

- **The last `menu` control cannot be removed.** With no pad and no
  keyboard it is the touch player's only way into the menu, and so into
  this editor (the touch-controls D7 refusal of `hide = ["menu"]`).
  Back+L3 held is the other way, and only if both of those buttons are
  still in the layout. A second `menu` may be added, and then either one
  can go. Migration keeps the old rule, so `hide = ["menu"]` is still
  refused.
- `touch.scale` and `touch.opacity` stay global keys that apply over
  any layout. The editor shows sizes before scale, and the readout says
  so when scale is not 1 (for example "Left stick · 150 pt ×1.25").
- Sizes stay in points, not fractions of the safe area. That is the
  existing format and AM's shipped layout, and a point is about the same
  physical size on a phone and a tablet. Positions in 0..1 of the safe
  area are what make one layout serve both landscape orientations.

## D9 Pausing

The toolkit has no guest pause: the menu itself freezes only the title's
input (`enhance_menu.h`: "the guest keeps running (no pause hook)"). The
editor does the same.

- The title reads a neutral pad with a frozen packet.
- Slot 0 is not live, so it reads as disconnected while the editor is
  open, exactly as while the menu is open.
- The game keeps running behind the editor.

The editor's entry row says "the game keeps running: pause it first".
TASKS gets a follow-up for a true pause (a guest-wide hold at the flip),
for the menu and the editor alike.

## D10 Drawing on the cached pieces

- **The snapshot** (`xbox_touch_snapshot`, in points) keeps its play items
  and gains:
  - per item: `input`, `label`, and `mark` (0 none, 1 selected, 2
    overlapped, 3 selected and overlapped);
  - `edit`, with up to 24 chrome items: the toolbar pills, the handle,
    the Remove pill, the readout, the confirm panel and its two buttons,
    and the grid.

  Its hash covers all of these, so a still editor publishes nothing.
- **`nv2a_ovl_touch_item`** gains `uint8_t mark` and `float h` (0: the
  kind's own height), and these kinds:
  - `NV2A_OVL_TOUCH_TOOL`: a rounded rect with a word, `pressed` meaning
    held or on;
  - `NV2A_OVL_TOUCH_HANDLE`: a small filled circle with a ring;
  - `NV2A_OVL_TOUCH_TEXT`: a word on a panel, the readout;
  - `NV2A_OVL_TOUCH_PANEL`: the confirm bar's backing, with its word;
  - `NV2A_OVL_TOUCH_GRID`: the 1/40 lines over the safe area, as thin
    quads.

  A mark is a second ring outside the control: the theme's accent for
  selected, its warning colour for overlapped. It is part of the piece's
  key, so selecting or moving one control rebuilds one or two pieces,
  never the pad.
- **Order:** the controls, then the grid, then the handle, the Remove
  pill and the readout, then the toolbar, then the confirm bar.
  Overlapped means that the drawn circles intersect, from the resolved
  items, with a FACE counted as its square.
- **Caps.** `NV2A_OVL_TOUCH_MAX` goes from 20 to 72 (48 play items and 24
  chrome). The cached piece pairs follow it. `PIECE_LABEL` goes from 16
  to 32. The TOUCH layer's vertex room `s_cap_vtx[NV2A_OVL_TOUCH]` grows
  to the smallest multiple of 4096 that holds the ctest's worst case:
  48 items and full chrome at 2160 lines, not cut. It stays at most
  61440, because indices are 16-bit and must stay below 65536. The
  command room stays 4.
- **Unchanged bytes.** A snapshot with no edit and the default layout
  gives today's list byte for byte: new fields zero, same items, same
  order. The overlay ctest's pinned sums for the 720 and 2160-line pads
  stay as they are.
- **Backends.** Metal, D3D11 (and dxvk-native), GLES and the SDL renderer
  draw the list as they do today. The SDL presenter's dirty range works
  unchanged. Nothing is backend-specific, so they agree by construction.
  The CPU rasteriser has no overlay; its reference raster in
  `tests/overlay` draws the new pieces for the checksum.

## D11 The menu

- **Controls page, Touch group** (still only when `xbox_TouchOffered()`),
  after `touch.scale`:
  - "Layout": its value is the active layout's name. A opens the Layouts
    view.
  - "Edit touch layout": an action. It is dimmed, with the reason, while
    the touch state is OFF ("Turn Touch controls on") or the TOUCH layer
    is not armed. Its help says "Move, resize, add and remove controls;
    the game keeps running: pause it first".
- **The Layouts view** (outside the editor):
  - "Default" (the game's), then "Custom (config.toml)" when it exists,
    then the saved layouts. Each row shows "active" on the active one.
  - A on a layout row loads it and makes it active (D3). Broken and newer
    files are marked and do nothing.
  - Then the actions for the selected layout (the shader Actions pattern,
    `confirm_row` for Delete): "Duplicate" (named "<name> copy", the
    Default too), "Rename" (`R_NAME`, saved layouts only) and "Delete"
    (confirmed; deleting the active layout makes Default active).
  - Every file action happens at once, never at the menu's Save.
- **The Layouts view inside the editor** has the same list. It also has:
  - "Save as new": the name editor. On Enter it writes `work` as a new
    file and makes it active. The editor keeps editing that layout
    (REBASE).
  - "Back to the editor".

  A on a layout loads it into the editor (REPLACE), behind the menu's
  dialog "Discard your changes to <name>?" when the edit is unsaved.
- **Done on Default or Custom** cannot overwrite (Default is read-only,
  Custom is keys). It saves `work` as a new layout named "Layout N", the
  first free N, makes it active, migrates Custom's keys (D3), and toasts
  "Saved as Layout N · rename it under Layouts". The overlay editor never
  asks for text; names are typed in the menu.
- **The name editor** gets two new `s_name_for` uses: a new layout and a
  rename. It rejects names that `_name_ok` refuses and slugs that are
  taken, with the existing status line.

## D12 Keys and environment

| Key | Type | Values | Default | Env |
|---|---|---|---|---|
| `touch.active_layout` | string | a saved layout's slug; `""` for the game's default (or Custom, D3) | `""` | `RECOMP_TOUCH_LAYOUT` (CONFIG, enhance keys) |

- **The existing keys.** `touch.layout.<control>` and `touch.hide` keep
  their meaning. They are the game's Default in `config.default.toml`,
  and Custom in a user file. Their docs say the editor replaces them.
- **No new trace or debug rows.** `RECOMP_TRACE=touch` logs the editor's
  gestures and results too. `RECOMP_DEBUG=touch_test` already shows the
  controls on a desktop. The editor needs no extra switch, because its
  mouse is on whenever it is open.
- **Docs.**
  - cat `docs/env.md`: a CONFIG row for `RECOMP_TOUCH_LAYOUT`, and the
    count and list in the Config tier's paragraph.
  - Toolkit `docs/runtime/config.md`, "Touch controls": the editor, the
    layouts, the file format (D4), and the migration.
  - `src/input/README.md`: the touch section.
  - `docs/reset-statics.md`: rows for the new statics.

## D13 Tests

- **`tests/input_touch`** (pure, every host), which already exists:
  - the built-in list equals today's layout at the four reference safe
    areas (items, places, sizes, kinds);
  - the legacy keys turned into a def (moves, sizes, hide, a/b/x/y, and
    the `menu` refusal);
  - Add, Remove and duplicates, the cap of 32 controls, the cap of 48
    items, the last-menu rule and SetFace;
  - Move and Resize clamping at every edge, with min, max, `touch.scale`
    and the 0.45 cap;
  - quantising, and Equal;
  - resolution of one def in both landscape orientations (mirrored safe
    insets), at 4:3, 16:9, 19.5:9 and a tiny window;
  - play with duplicates (OR, the last finger on a stick wins, the slide
    within a cluster);
  - action buttons calling the bridge on press, release and release-all;
  - the hit tests for the toolbar, the handle (including a corner moved
    inward at an edge), the Remove pill, controls and empty space;
  - the editor machine driven by synthetic fingers and commands: select,
    drag, grid snap, the handle, pinch, the wheel, Done with and without
    a change, Cancel with no change, Cancel → CONFIRM → Discard or Keep,
    Reset then Cancel, Add and Layouts going AWAY and coming back with ADD,
    RESUME and REPLACE, a full layout, a rotation mid-drag, the
    background, and a third finger;
  - the vis machine with EDIT: a pad or a key while editing, the menu
    open while editing, and an end to SHOWN or HIDDEN_PAD;
  - the ring and the slot under two threads: a stress case that checks no
    command is lost and that results come in order.
- **`tests/touch_layout`** (new; `enhance_touch_layout.c` with
  `recomp_cfg`, `enhance_cfg` and `file_browser`, in a temp dir):
  - parse and serialise, with a byte-exact round trip;
  - each refusal, the broken and newer states, and the 32 cap;
  - list, rename, delete and the free name;
  - `touch.active_layout` with no file;
  - migration from `touch.layout.*` and `touch.hide` in the title file
    and in `config.toml` (the keys removed, the file written, the active
    key set; a failed write keeps the keys);
  - `RECOMP_CONFIG=none`.
- **`tests/enhance_menu`** (exists):
  - the Touch group's rows, offered and dimmed;
  - Edit → `ST_TOUCH_EDIT` with the neutral pad and the hidden MENU layer;
  - a scripted edit through the touch API ending in Done: the file
    written, `touch.active_layout` set, and the menu's unsaved count
    unchanged;
  - Cancel, which writes nothing;
  - the Add view adding an action;
  - the Layouts view: Load, Duplicate, Rename and Delete, and the
    unsaved dialog;
  - the keys and pad commands;
  - the Controls page's pinned draw sums updated once, for the two new
    rows.
- **`tests/overlay`** (exists): the pinned default-pad sums unchanged, a
  cached against direct check of the edit chrome over a drag and a
  select, the worst case not cut at 2160 lines, and new pinned sums for
  an editor frame.
- **`tests/input_actions`** (exists): a touch press fires once, `down`
  holds and releases, a dormant action refuses, and a pad-fireable one
  reaches the fired hook.

## Risks

- **The menu's state machine is large.** `ST_TOUCH_EDIT` is a new state
  next to `ST_OPEN`, and every `s_state` test needs checking. The ctest
  drives every exit (Done, Cancel, Add, Layouts, and `menu.open`).
- **Fingers crossing the menu boundary.** The pointer finger that taps
  "Edit touch layout" or an Add row must not land in the editor. The
  existing release on menu close covers it; a ctest checks it.
- **Room.** More items and more vertices cost memory only while the
  layer is armed (phones and tablets): about 5 MB at 61440 vertices over
  three buffers. The ctest picks the smallest room that fits.
