## Where the work goes

| Repo | Branch | Worktree |
|---|---|---|
| Toolkit | `touch/layout-editor`, off `posix-host/portability` 38d5f8fa | `wt/touch-layout/xboxrecomp` |
| cat | `touch-layout/spec`: this spec and the `docs/env.md` row | `wt/touch-layout/cat` |

No CLI or game branch: Auto Modellista's `[touch]` keys become its
Default unchanged.

**Mac rules.**

- `export DEVELOPER_DIR=/Library/Developer/CommandLineTools`.
- Build only the ctest targets the task needs, in
  `wt/touch-layout/xboxrecomp/build/posix-ctest`.
- Run `df -h /` before anything over 200 MB. While the Mac is under its
  40 GB floor, there are no full ctest runs and no game, iOS or Android
  builds on it.
- The phone and the iPad are the orchestrator's (section 10).

## 1. The layout model (D2)

- [x] 1.1 `src/input/touch_layout.h`: `enum xbox_touch_input` and its
  names, `struct xbox_touch_ctl`, `struct xbox_touch_layout_def`, the caps
  (32 controls, 48 items), and the operations (Add, Remove, Move, Resize,
  SetFace, Equal, Quantise, default list, legacy keys to def).
- [x] 1.2 `touch_layout.c`: the built-in list from today's `k_default[]`,
  the kind and default size of each input, and quantising (1/1000, whole
  points).
- [x] 1.3 The clamps: 24..400 pt, 0.45 of the shorter side over
  `touch.scale`, the centre inside the area, Move and Resize in the
  area's frame, and the last-menu rule.
- [x] 1.4 Legacy migration: `xbox_TouchParsePlace` and `_ParseHide`
  build a def (a/b/x/y into a FACE's mask, `menu` still refused).
- [x] 1.5 Resolution of a def into `out->it[]`: items, FACE expansion as
  today, `tilt_centre` and unknown actions not shown, hit tests over
  items.
- [x] 1.6 `tests/input_touch`: the D13 model cases. The first case pins
  that the built-in list resolves to today's layout at the four reference
  areas.

## 2. Play with a def (D2, D7)

- [x] 2.1 `touch.h`/`.c`: `xbox_touch_config` carries the def (drop
  `place[]` and `hidden`), targets become item indices, and the snapshot
  items carry `input` and `label`.
- [x] 2.2 Duplicates: buttons and the D-pad OR together, the last finger
  down drives a stick, and slides stay within a cluster or among single
  face, Black and White buttons. `s_sticks` is set from any copy.
- [x] 2.3 Action buttons: `xbox_TouchSetActionFn`, called on press,
  release and release-all. Action items play nothing into the Duke
  state.
- [x] 2.4 `src/enhance/enhance_touch.c`: build the def from the files
  (Default from `config.default.toml`, Custom over it from the user
  files) and publish it. The startup line's "moved/hidden" counts become
  "<n> controls (<layout>)".
- [x] 2.5 `tests/input_touch`: the play cases (duplicates, the stick
  rule, slides, the action bridge). Every existing case passes on the
  built-in list.

## 3. The editor (D5, D6)

- [x] 3.1 `src/input/touch_edit.h`: states, result kinds, commands, the
  request slot, the ring (16) and the result slot.
- [x] 3.2 `touch_edit.c`: the hit order (toolbar, handle, Remove,
  control, empty), select, drag with a 6 pt threshold, grid snap, the
  handle, pinch, the wheel, Remove, Reset, Done and Cancel with the
  CONFIRM state, AWAY, and the commands (ADD with free-spot placement,
  RESUME, REPLACE, REBASE, CANCEL, DONE, REMOVE, NUDGE, END).
- [x] 3.3 The toolbar's place: centred, in the band (top, middle or
  bottom) that covers the fewest controls, chosen at begin and after a
  drop that lands under it.
- [x] 3.4 `touch.c`: `XBOX_TOUCH_VIS_EDIT`. Fingers go to the editor in
  EDIT, and to the menu's pointer while the menu is open. Neutral pad on
  entry, slot 0 not live, the log lines.
- [x] 3.5 The edit part of the snapshot: marks (selected, overlapped)
  and the chrome items in points. The hash covers them.
- [x] 3.6 `tests/input_touch`: the D13 editor and vis cases, plus the
  two-thread ring and slot stress case.

## 4. Drawing (D10)

- [x] 4.1 `nv2a_overlay.h`: `mark`, `h`, and the kinds TOOL, HANDLE,
  TEXT, PANEL and GRID. `NV2A_OVL_TOUCH_MAX` 72.
- [x] 4.2 `nv2a_overlay_touch.c`: draw the new kinds and the mark rings.
  The piece key gains `mark`, `h` and the 32-byte label. The grid is one
  piece keyed by the area.
- [x] 4.3 `nv2a_overlay.c`: the TOUCH vertex room, the smallest that
  holds the worst case, at most 61440.
- [x] 4.4 `fb_present_sdl.c`: `touch_face` by input (actions as a word
  pill), and `touch_compose` maps the chrome (positions, `h`, labels).
- [x] 4.5 `tests/overlay`: the default pad's pins unchanged, cached
  against direct over an edit drag and a selection, the worst case not
  cut at 2160 lines, the new pinned sums and the reference rasters
  (review the PPMs before pinning).

## 5. Window feed (D5)

- [x] 5.1 `touch_sdl.c`: in EDIT the mouse is a finger on every host,
  and the wheel goes to the editor. These events are taken, so the mouse
  look source and the menu pointer do not see them. A safe-area change
  ends a gesture.
- [x] 5.2 Fingers on a direct touch device: unchanged routing, with the
  editor in EDIT.

## 6. Files, active layout and migration (D3, D4)

- [x] 6.1 `src/enhance/enhance_touch_layout.c`/`.h`: parse (aot), the
  refusals, the broken and newer states, the serialiser (byte-exact),
  save with `fb_write_atomic` (folder created), and list, rename, delete
  and the free name. Names and slugs come from the shader profile
  helpers.
- [x] 6.2 `enhance_touch.c`: `touch.active_layout` with its env bind,
  loading the file, the not-found line, the ignored-legacy line, and
  Default and Custom as the list's first entries.
- [x] 6.3 Save paths on the menu thread: overwrite, the new "Layout N",
  Save as new, and the migration patch (one per user file, the keys kept
  on a failed write). Setting and clearing `touch.active_layout` goes
  through `enhance_cfg_patch`. `RECOMP_CONFIG=none` writes nothing.
- [x] 6.4 `recomp_env.h`: `RECOMP_TOUCH_LAYOUT` (CONFIG, enhance keys).
- [x] 6.5 New `tests/touch_layout` (D13). Add it to the POSIX ctest list
  (`tests/posix_ctest.sh` or its CMake list, as the other enhance
  ctests).

## 7. Actions on the touch screen (D7)

- [x] 7.1 `enhance_actions.c`/`.h`: `enhance_action_touch(id, down)`
  (fire on the edge through the factored `toolkit_fire`, the fired hook
  for pad-fireable actions, and the `touch_down` bit ORed into `down`),
  and `enhance_action_offered(id)`.
- [x] 7.2 `enhance_touch.c`: the bridge, with name-to-id lookup cached
  per published config, and labels filled at load.
- [x] 7.3 `tests/input_actions`: a touch press fires once, `down` holds
  and releases, a dormant action refuses, and the fired hook runs.

## 8. The menu (D6, D11)

- [x] 8.1 `ST_TOUCH_EDIT`: entered from the row, with the MENU layer
  hidden, the neutral pad, the actions quiet, and keys and pad mapped to
  commands. `menu.open` means Cancel. The end goes to `ST_CLOSING`.
  Check every `s_state` test.
- [x] 8.2 `enhance_touch_edit_begin` and `_poll`: SAVE, CLOSE, ADD and
  LAYOUTS handled on the menu thread, and the toasts.
- [x] 8.3 The Touch group rows "Layout" and "Edit touch layout"
  (dimmed with a reason, and the "pause it first" help).
- [x] 8.4 The Add view, a Controls sub-view: the inputs with their
  glyphs (Centre only when tilt is offered), then the action groups
  without `menu.open`, with dormant ones marked. Picking sends ADD, and
  closing sends RESUME.
- [x] 8.5 The Layouts view, in and out of the editor: Load (with the
  unsaved dialog in the editor), Save as new, Duplicate, Rename (name
  editor), Delete (confirm), Back to the editor, and greyed rows under the
  env force. Broken and newer files are marked.
- [x] 8.6 `tests/enhance_menu`: the D13 menu cases, and the Controls
  page's pinned draw sums updated once.

## 9. Docs

- [x] 9.1 Toolkit `docs/runtime/config.md`, "Touch controls": the editor,
  the layouts, the file format, `touch.active_layout`, the migration, and
  the key table row.
- [x] 9.2 `src/input/README.md` (touch section) and
  `docs/reset-statics.md` (the new statics).
- [x] 9.3 cat `docs/env.md`: the `RECOMP_TOUCH_LAYOUT` row, and the
  Config tier count and list.
- [x] 9.4 cat `TASKS.md` follow-ups:
  - import and export of layout files (with the overlay rework's file
    picker);
  - a true pause for the menu and the editor (D9);
  - a portrait layout, if the apps ever allow portrait;
  - optionally, moving the slug helpers out of `shader_profile.c` into a
    shared name module.

## 10. Verification

- [ ] 10.1 Gates on the Mac (CommandLineTools):
  - the ctests `input_touch`, `touch_layout`, `input_actions`,
    `enhance_menu`, `overlay`, `overlay_theme` and `enhance_tilt`, built
    one by one in `build/posix-ctest`;
  - the full `tests/posix_ctest.sh build/posix-ctest` (0 FAIL) once the
    Mac is above its disk floor, or in the orchestrator's queued round;
  - `-Wall -Wextra` clean on the changed files.
- [ ] 10.2 Mac hands-on (Metal), when the disk allows a game build
  (`df -h /` at least 40 GB free; otherwise the orchestrator schedules
  it). Run BLiNX 2 with `RECOMP_TOUCH_CONTROLS=on RECOMP_DEBUG=touch_test
  SDL_AUDIODRIVER=dummy`, then:
  - open the editor from Controls;
  - drag, use the handle and the wheel, toggle Grid, Add (a pad input and
    a toolkit action), Remove, Reset;
  - Cancel through the guard, then Done (Layout 1 written);
  - Layouts: Save as new with a typed name, Rename, Duplicate, Load,
    Delete;
  - check `config/config.toml` and `config/touch-layouts/`;
  - take window shots of the editor for the trail.
- [ ] 10.3 Goldens (the change touches input and the overlay): BLiNX 2,
  and BLiNX 1 on Metal (Mac) and on D3D11 (the PC, natively on Windows
  when it is up, else on the Linux/Proton host or the Deck), on the branch head.
  Expected: unchanged.
- [ ] 10.4 `sh notes/build-all.sh` with `TOOLKIT=<this worktree>` (BLiNX
  2 and BLiNX 1, macOS and Windows) before the toolkit merge.
- [ ] 10.5 Owed hands-on, Android phone (Moto Edge 20 Lite, Auto
  Modellista): the racing Default listed and read-only, an edit with
  pinch and handle, a second RT, Done to Layout 1, rotation both ways,
  the Back button cancelling, a mod action button, and the touch-steer
  feel unchanged (draw cache: no new cost while not editing).
- [ ] 10.6 Owed hands-on, iPhone 17 Pro and iPad Pro M4 (BLiNX 1 or 2):
  editing near the Dynamic Island and the home indicator, the system
  keyboard for Save as new and Rename, a layout saved on one orientation
  and checked on the other, and a migration from hand-written
  `touch.layout.*` keys.

## 11. Review and close

- [ ] 11.1 Review of `touch/layout-editor`. The branch's agent fixes
  the findings.
- [ ] 11.2 Squash-merge the toolkit and cat branches (orchestrator).
  Update TASKS.md and archive this change.
- [ ] 11.3 After the merge:
  - copy the untracked notes to `notes/touch-layout/`;
  - remove `wt/touch-layout` (`git worktree remove --force`, then
    `benchdb plan` and `benchdb clean` for the worktree and the
    scratchpad), and keep the branches;
  - move any raw run output (window shots, logs) out of the worktree to
    `runs/touch-layout/`.
