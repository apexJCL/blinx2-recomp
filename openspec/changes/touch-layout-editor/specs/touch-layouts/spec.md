## Purpose

Defines how a player edits the on-screen touch controls and keeps them as
named layouts: the editor over the game, moving, resizing, adding and
removing controls, the layout files beside `config.toml`, the game's
read-only default, and the migration from the `touch.layout.*` keys.

## ADDED Requirements

### Requirement: The Controls page opens the layout editor
When the touch rows are offered, the in-game menu's Controls page SHALL
show an "Edit touch layout" row in its Touch group. Activating it SHALL
close the menu and show the touch controls with editing handles and a
toolbar holding Done, Cancel, Reset, Add, Layouts and Grid. The row SHALL
be dimmed with its reason while the touch controls are off or their
overlay layer is not armed. While the editor is open the title SHALL read
a neutral pad with a frozen packet number, as it does while the menu is
open, and no host action binding SHALL fire.

#### Scenario: Open the editor by touch
- **WHEN** a player with no pad taps the menu button, opens Controls and taps Edit touch layout
- **THEN** the menu closes, the controls show with a toolbar and handles, and the game reads no presses

#### Scenario: Touch controls off
- **WHEN** `touch.controls` is `"off"` and the player opens the Controls page
- **THEN** Edit touch layout is dimmed with "Turn Touch controls on"

### Requirement: Controls are moved, resized and kept on the screen
In the editor, dragging a control SHALL move it, and selecting a control
SHALL show its size readout, a corner handle and a Remove button.
Dragging the corner handle, pinching the control with two fingers, or
turning the mouse wheel over it SHALL resize it about its centre. A
control's size SHALL stay between 24 and 400 points and at most 0.45 of
the safe area's shorter side after `touch.scale`. Its whole shape SHALL
stay inside the safe area. With Grid on, positions SHALL snap to a 1/40
grid of the safe area and sizes to 8 points. Overlapping controls SHALL
be allowed and drawn with an overlap mark.

#### Scenario: Drag past the edge
- **WHEN** the player drags the left stick past the left edge of the screen
- **THEN** the stick stops with its rim on the safe area's left edge

#### Scenario: Pinch to grow
- **WHEN** the player selects the A button and spreads two fingers on it to twice their starting distance
- **THEN** A doubles in size, up to the maximum, and its centre stays where it was

#### Scenario: Overlap shown
- **WHEN** the player drops the D-pad over the left stick
- **THEN** both stay where they were placed and both carry the overlap mark

### Requirement: Controls are added and removed
The Add button SHALL list every Duke input (the left and right sticks,
the D-pad, the face cluster, A, B, X, Y, Black, White, LT, RT, Back,
Start, L3, R3 and the menu button), the tilt Centre button where tilt
steering is offered, and the host actions the Controls page lists except
`menu.open`. Picking one SHALL add a new control near the centre of the
screen, selected, even when the layout already has that input. Remove
SHALL take any selected control, sticks included, except the layout's
last menu button. A layout SHALL hold at most 32 controls and 48 drawn
buttons. An added action button SHALL fire its action when pressed and
hold it down while the finger stays.

#### Scenario: A second A button
- **WHEN** the player adds A to a layout that already has the face cluster and places it bottom left
- **THEN** pressing either the cluster's A or the new A presses A in the game

#### Scenario: Remove a stick, then add it back
- **WHEN** the player removes the right stick, saves, then adds Right stick from Add
- **THEN** a right stick appears near the centre and plays the right stick

#### Scenario: The last menu button stays
- **WHEN** the player selects the only menu button
- **THEN** no Remove button is shown and the readout says the menu button is kept

#### Scenario: A mod action on the screen
- **WHEN** a mod registered an action that the Controls page lists, and the player adds it and taps it during play
- **THEN** the action fires once, as its key binding would

### Requirement: Done, Cancel and Reset end or undo an edit
Done SHALL save the edited layout and return to the game. Cancel SHALL
return to the game with nothing saved. When there are unsaved changes it
SHALL first ask "Discard your changes?" with Discard and Keep editing.
Reset SHALL replace the edit with the game's default layout and save
nothing until Done. On a keyboard, Esc SHALL act as Cancel and Enter as
Done. On a pad, B SHALL act as Cancel and Start as Done. The `menu.open`
action SHALL act as Cancel.

#### Scenario: Cancel guards changes
- **WHEN** the player moves a control and taps Cancel
- **THEN** the editor asks to discard; Keep editing returns to the edit with the move kept, and Discard closes it with the old layout in force

#### Scenario: Reset then Cancel
- **WHEN** the player taps Reset and then Cancel and Discard
- **THEN** the layout in force is the one before the edit, and no file changed

### Requirement: Layouts are saved, loaded, renamed and deleted by name
Each saved layout SHALL be one TOML file in the game's user config
folder, under `touch-layouts/`, beside `config.toml`. The key
`touch.active_layout` SHALL name the layout in force, and an absent or
empty value SHALL mean the game's default. The game's default layout
SHALL be listed as "Default" and SHALL be read-only. The Layouts view
SHALL load, duplicate, rename and delete layouts and save the edit as a
new named layout. Names SHALL be typed with the menu's rename editor,
using the system keyboard through text input or the menu's on-screen
keyboard. Done on a saved layout SHALL overwrite its file. Done on
Default SHALL save a new layout named "Layout N", make it active and say
so. Loading, saving, renaming and deleting SHALL take effect at once, not
at the menu's Save. A layout file SHALL be written whole, through a
temporary file renamed over the old one.

#### Scenario: Save as new and load later
- **WHEN** the player edits, opens Layouts, saves as new under "Thumbs", and later loads Default and then Thumbs
- **THEN** the controls return to the Thumbs places each time it is loaded, and `touch.active_layout` names it

#### Scenario: Default is read-only
- **WHEN** the player edits the Default layout and taps Done
- **THEN** a new layout "Layout 1" is written and made active, and Default still loads the game's own layout

#### Scenario: Delete the active layout
- **WHEN** the player deletes the active layout and confirms
- **THEN** its file is removed and the game's default layout is in force

#### Scenario: A broken file
- **WHEN** a layout file does not parse
- **THEN** it is listed as broken, it cannot be loaded, and the editor never writes over it

### Requirement: Layouts serve both landscape orientations
A control's position SHALL be stored as a fraction of the screen's safe
area, and its size in points. The same layout SHALL resolve in either
landscape orientation, keeping clear of the notch, the Dynamic Island
and the home indicator on the side where each sits.

#### Scenario: Rotate the phone
- **WHEN** the player saves a layout holding the phone with the notch on the left, then turns it around
- **THEN** every control keeps its place relative to the safe area and stays clear of the notch

### Requirement: Existing touch layout keys keep working
With no saved layout and no `touch.active_layout`, the controls SHALL be
exactly those of today: the built-in pad, the game's `touch.layout.*` and
`touch.hide` from its shipped defaults, and the player's own from
`config.toml`. Player keys of that kind SHALL be listed as "Custom
(config.toml)". The first save of an edit made from Custom SHALL write a
layout file, set `touch.active_layout`, and then remove those player keys
from the file that held them. The keys SHALL be removed only after both
writes succeed: if either fails, the keys stay, and the menu SHALL say
that the layout is not kept as active for the next start.

#### Scenario: Auto Modellista's racing pad is its default
- **WHEN** Auto Modellista starts on a phone with no saved layout
- **THEN** its racing layout from its shipped defaults is in force and is listed as Default

#### Scenario: Migrate hand-written keys
- **WHEN** `config.toml` holds `touch.layout.left_stick` and `touch.hide`, and the player edits and taps Done
- **THEN** a layout file holds the result, `touch.active_layout` names it, and `config.toml` no longer holds those keys

### Requirement: Stock behaviour and goldens are unchanged
Desktop hosts SHALL keep the touch controls off by default. A run with
`RECOMP_CONFIG=none` SHALL read no layout files and SHALL write none. The
touch layer's draw list for the default layout with no editor open SHALL
stay byte for byte as before this change. The editor SHALL draw on the
same overlay layer as the controls, so Metal, D3D11, GLES and the SDL
renderer show it alike.

#### Scenario: Golden run
- **WHEN** a golden runs on macOS, Linux or Windows
- **THEN** no touch control, layout file or editor is involved, and the frames match the reference

#### Scenario: Editor on a Mac with a mouse
- **WHEN** the game runs on a Mac with `RECOMP_TOUCH_CONTROLS=on` and `RECOMP_DEBUG=touch_test`, and the player opens the editor
- **THEN** the mouse moves controls by dragging, resizes the selected control with the wheel or the handle, and uses the toolbar
