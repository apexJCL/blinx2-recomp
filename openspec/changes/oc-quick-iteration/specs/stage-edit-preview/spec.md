## ADDED Requirements

### Requirement: Placement deltas preview live in the running game
When `mods."stage_edit.enable"` is `on`, the `stage_edit` mod SHALL watch
`<dir>/<stage>.toml` for the current stage. Each pos or rot edit in the
enemy, item or collectible set SHALL be applied to the record in guest
memory, and to the live objects made from that record, on the first frame
with `stage_play_mode` 0 after the file settles.

#### Scenario: Enemy moved in the editor
- **WHEN** the user moves an enemy in Godot and saves, while the game is
  in that stage
- **THEN** within 2 s the enemy stands at the new position, and a respawn
  or retry puts it there again

### Requirement: Structural edits apply on a stage restart
Adds, removes, and edits in the gimmick, emitter or ambient sets SHALL be
applied at the next area setup. The "Apply and restart stage" action SHALL
restart the current stage through the game's stage switch, and then place
the player at the delta's focus point.

#### Scenario: Enemy added
- **WHEN** the delta adds a copy of an enemy and the user picks "Apply and
  restart stage"
- **THEN** the stage loads with the copy at its position, and the player
  stands at the focus point

### Requirement: Boot to a stage
With `mods."stage_edit.boot" = "<stage>[:<mission>]"`, the mod SHALL take
the game from PRESS START into that stage, switch to the mission when one is
given, and teleport to the delta's focus point when one is given.

#### Scenario: Boot to M21
- **WHEN** the game starts with `RECOMP_STAGE_EDIT=on` and
  `RECOMP_STAGE_EDIT_BOOT=M21`
- **THEN** the M21 stage loads without menu input past PRESS START

### Requirement: Deltas are checked before any write
Each delta row SHALL carry an fnv1a32 hash of the original record. A row
whose hash does not match guest memory, whose key does not exist, or that
goes past a cap SHALL be refused alone, with a toast and a log line. A file
for another game or release, or of a newer format version, SHALL be refused
as a whole. Every write SHALL be journaled and revertible.

#### Scenario: Stale export
- **WHEN** a row's check does not match the running game's record
- **THEN** that row is not applied, the other rows are, and the toast names
  the refused row

#### Scenario: Revert all
- **WHEN** the user picks "Revert all" and restarts the stage
- **THEN** every record and table slot holds its original bytes, and the
  stage is stock

### Requirement: The Godot export edits placements and saves the delta
`xbr extract` SHALL write an editor plugin into the Godot project. The
plugin SHALL let placement nodes be moved, copied and removed, save the
changes as a v1 delta under `<out>/edits/`, and reapply that delta when the
scene opens. A re-extract SHALL keep `<out>/edits/`.

#### Scenario: Re-extract keeps the work
- **WHEN** the user saves edits, then runs `xbr extract` again, then opens
  the stage
- **THEN** the edits show on the placement nodes

### Requirement: Off is stock
With the mod off (the default), the mod SHALL read no delta and write no
guest memory. `game.toml` `[golden] enhance_stock` SHALL list
`"mods.stage_edit.enable" = "off"`.

#### Scenario: Goldens
- **WHEN** the goldens run with the mod off
- **THEN** their verdicts are unchanged
