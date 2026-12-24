## Why

The on-screen touch controls (openspec change touch-controls, archived
2026-12-03) play well on the iPad and the phones, but a player
can change their layout only by typing `touch.layout.<control>` and
`touch.hide` into `config.toml`. Auto Modellista already needs a layout of
its own (a racing pad, shipped in its `config.default.toml`), and players
hold their devices differently. The user asked for an editor (
2026-12-03; scope 2026-12-07). The player should be able to:

- load and save touch control layouts;
- modify a layout:
  - re-arrange controls,
  - resize controls,
  - add and remove buttons.

## What Changes

Toolkit (`posix-host/portability`), game-agnostic, no per-game code:

- **The layout becomes a list of controls** (`src/input/touch_layout.c`,
  pure). Each control is an input (a stick, the D-pad, the face cluster,
  one face button, Black, White, a trigger, Back, Start, L3, R3, the menu
  button, the tilt Centre button, or a registered host action), a centre
  in the safe area and a size. Duplicates are allowed. The fixed table of
  thirteen controls becomes the built-in default list. The existing
  `touch.layout.<control>` and `touch.hide` keys build that list, so every
  existing config, including Auto Modellista's racing layout, reads as
  before.
- **An editor** (`src/input/touch_edit.c`, pure, run by the window
  thread). It opens from a new "Edit touch layout" row on the Controls
  page. The menu closes and the controls show with handles; the title
  reads a neutral pad, as it does while the menu is open.
  - Drag a control to move it, with an optional snap grid.
  - Resize a control by pinching it, by its corner handle, or with the
    mouse wheel.
  - Select a control to see a size readout and a Remove button.
  - Controls are held inside the safe area, between a minimum and a
    maximum size. Overlaps are allowed and marked.
  - A toolbar holds Done (save), Cancel (discard, with a guard for
    unsaved changes), Reset (the game's default), Add, Layouts and Grid.
  - The mouse works everywhere the controls show, so the Mac can test the
    editor with `RECOMP_DEBUG=touch_test`.
- **Add and Layouts are menu views.** Add opens a list of every Duke
  input, plus the host actions the Controls page lists. Layouts opens the
  saved layouts with Load, Save as new, Rename, Duplicate and Delete.
  Names are typed with the menu's rename editor: the system keyboard
  through SDL text input, or the menu's on-screen keyboard.
- **Named layouts on disk.** Each layout is a small TOML file in
  `<root>/config/touch-layouts/<slug>.toml`, beside `config.toml`. The new
  key `touch.active_layout` names the active one. The game's default is
  the read-only "Default". The first save of a layout edited through the
  old keys moves those keys out of `config.toml` into a file.
- **Host actions on the touch screen.** A new
  `enhance_action_touch(id, down)` fires an action and holds it down, as
  a held key does. It is the only change to the actions layer.
- **Drawing** stays on the TOUCH layer's cached pieces. New
  item kinds draw the toolbar, the handles, the selection and overlap
  marks, the readout, the grid and the confirm bar. The layer has more
  room for added controls. A list with no editor and the default layout
  stays byte for byte as it is today (the overlay ctest pins it).
- **Keys**: `touch.active_layout` (`RECOMP_TOUCH_LAYOUT`), with rows in
  cat `docs/env.md` and the toolkit's `docs/runtime/config.md`.

Not in scope: importing and exporting layout files (this needs the
overlay rework's file picker; filed as a follow-up), a portrait layout
(the touch layer has none), undo beyond Cancel and Reset, a true pause of
the game (the toolkit has none; see design D9), and per-control opacity
or labels.

## Impact

- **Hosts.** The editor is for Android, iOS and iPadOS, where the touch
  controls show. It also works with a mouse anywhere the controls show:
  under `RECOMP_DEBUG=touch_test` on the Mac (Metal), and on a Linux
  touch screen. Windows builds it, but the controls never show there.
- **Backends.** The TOUCH layer is a draw list that Metal, D3D11, GLES and
  the SDL renderer already draw the same way, so no backend changes. The
  CPU rasteriser has no overlay.
- **Stock and goldens.** No change. The touch controls stay off on
  desktops, and goldens run with `RECOMP_CONFIG=none`. With no saved
  layout and no new key, every config resolves to the same controls in
  the same places. The TOUCH list for the default layout keeps its pinned
  bytes. The goldens still run because this touches input and the overlay
  (CLAUDE.md gate).
- **Games.** None needs a change. Auto Modellista's `[touch]` keys become
  its read-only Default.
- **Upstream.** Toolkit only. It sits on the fork's touch layer, which is
  not upstream yet, so it is fork-only until the touch controls go
  upstream.
- **Tests.** `tests/input_touch` gains the layout model and the editor's
  machine. A new `tests/touch_layout` covers the file format, the folder
  and the migration. `tests/enhance_menu` covers the rows and the edit
  round trip, and `tests/overlay` the new pieces.
