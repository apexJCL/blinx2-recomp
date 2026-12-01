## Context

Research for the tracker items (2026-11-28) covered three topics: the
boot and stage flow, the area setup, and the mod API with the Godot export.
This section holds the facts the decisions rely on.

**Placements.**
- Every placement table is in main `.data` (VA 0x3E14C0-0x103DB3C, flags 7:
  writable, preloaded, never reloaded by a section switch). Each table is a
  list of `{u32 count, u32 records*}` headers, indexed by stage plus layer
  (the entry).
- All the records sit in 0x451898-0x484158.
- Record layout: +0 class dword, +4 pos (3 f32), +0x14 rot (radians),
  +0x24 the per-class fields.
- Strides: enemy 0x5C, item and collectible 0x28, gimmick 0x2C, emitter
  0x28, ambient 0x30 (`game.toml` `[[extract.placement_set]]`;
  archive/2026-11-03-placements-spike).
- Entries are shared:
  - an area's first stage loads `[s]`, `[s+1]` and `[s+4]`;
  - the x-4 boss stages load their enemies from `[s-2]`.

**Loaders.**
- `stage_area_setup` `sub_000606F0` is a full stage load. It runs the
  enemy, ambient, extra-enemy, gimmick, item (with collectibles) and
  emitter loaders, in that order, and each reads the tables directly.
- It is already a hand wrapper in `src/recomp_manual.c`, with
  `free_cam_stage_start` and `ent_api_area_setup(0/1, stage_start)` around
  the body. A hook slot cannot share it (entity-mod-api D9).
- Enemies keep their placement pointer at obj+0x10. A respawn reads the
  placement's pos again, and the respawn gate `sub_00050470` tests the
  placement's pos and rot.
- Items keep the record index at +0xD and the type at +0x2, but no pointer.

**Retry.**
- `stage_area_init` `sub_00075210` runs teardown, `sub_000606F0(2,0)`,
  `sub_00078350`, then `stage_snapshot_restore` (`sub_00076030(1)` ->
  `sub_001A90F0`).
- The restore copies the checkpoint's time-record frame back over every
  registered region: the enemy list header 0xAF0E88 and pool 0xADE790,
  each item slot, and the player structs. After a retry, enemies and items
  are back in their checkpoint state, not at the freshly loaded records.
- The game starts a retry by setting `stage_play_mode` 0xAE46EC = 4, in a
  stage (`[0xAE73F0] & 0x7F == 4`) with the checkpoint flag 0xAE73FC set.

**Stage switch.**
- In the hub or a stage, these writes do what `stage_scene_switch`
  `sub_00062640` and `stage_end` `sub_00062550` do:
  `[0xB871AC] = s; [0xAE7424] = 0xA; [0xEC4CF8] = 0; [0xEC4CE0] = 0;
  [0xAE46EC] = 2`. They are proven for s = 0 (pad_input `HUB_STAGE1`).
- The stage load (scene 4, 0x631CD) runs the setup with no teardown and
  takes a fresh checkpoint (0x6324D).
- At PRESS START, the SELECT A STAGE confirm writes:
  - the difficulty at `[0x5F4718]+0x8340`;
  - `0xAE5F04 = 0`;
  - `0xB871AC` = the stage;
  - `0xAE7424 = 0xA`;
  - then title state `0x5EB620 = 0x13`.
- A mission switch, `stage_mission_switch` `sub_000E42D0(n)`, runs no
  area setup. The goal-state poke `[0xB8BD50] = 6` (preset `STAGE1_2`)
  drives the game's own path to mission 2.

**Teleport.**
- The game's goal sequence (`evt_goal_sequence`, `recomp_0009.c`
  ~38086-38600) teleports a player in four steps:
  1. get the object (`sub_000F1DC0`, ecx = index);
  2. detach a ride (`sub_000F4E80`, eax = obj);
  3. write pos +0xEC/+0xF0/+0xF4;
  4. for 2P, freeze the players (`sub_000F1C20`).
- `walls_mod.c` `go_to` writes pos +0xEC and previous pos +0xF8, zeroes
  the velocity (+0x130, +0x138, +0x140) and sets state +0x34 = 0.

**Time records.**
- The budget is 92,160 bytes with at most 0x20 regions. 5-1 uses 89,650.
- A region past the budget is dropped silently.
- REW restores the same regions as the checkpoint; spawns made during
  REW are undone.
- The RAM cache breaks REW, so test runs set `RECOMP_STORAGE_RAM_CACHE=0`.

**Mod API v10.**
- It has `on_frame` (guest thread), `guest_call`, `guest_alloc` (one block
  per mod, sized at the first call, never freed), `toast`, `status`,
  `menu_add`, descriptor ACTION controls, `draw3d_*` and `cfg`.
- It has no file API. Cat mods use host stdio directly (`entities_mod.c`,
  `walls_mod.c`).
- v10's "pad script actions" let a recording fire a mod's action. They do
  NOT let a mod start a pad script or press a button. The boot research
  read it the other way. D5 corrects that.

**Toolkit TOML reader.**
- `recomp_cfg` reads scalars, scalar arrays and tables.
- `recomp_cfg_load_string_aot` also reads `[[name]]` arrays of tables
  (one level, "name.N.key").
- It reads no inline tables.

**Godot export.**
- The CLI (0d3866a) names nodes `<set>_l<layer>_<index>_cls<class>`.
- Node extras hold set, layer, index, class, variant, flags and
  rotation_radians. `placements.json` adds `position` and `raw` hex.
- A set node carries Rx(pi) for `placement_world = "-y"`. A placement
  node's local translation is the record's game-world position. Its basis
  is Rx(pi)·Rz·Ry·Rx.
- Checked on Godot 4.7.2: `get_meta("extras")` keeps the extras, with ints
  as floats. `Basis.from_euler(v, EULER_ORDER_ZYX)` equals Rz·Ry·Rx.
- Angles that have built up (456.93 rad) do not round-trip, so the plugin
  compares bases, not angles.
- `extract_stage` runs `rmtree` on `stages/<S>/` and rewrites the `.tscn`.
- The placements instance is not editable.

## Goals / Non-Goals

**Goals:**
- Edit, save in Godot, and see the change in the running game:
  - under 2 s for a move of an enemy, item or collectible (tier A);
  - one stage load for anything else (tier B).
- Boot straight to a stage and mission with one setting, landing at a
  focus point.
- Teleport to the focus point on demand.
- A delta that a wrong dump, a stale export or a typo cannot turn into
  corrupt guest memory. Each bad row is refused alone and named in a toast
  and the log.
- Off by default. With the mod off, the game runs the stock path and the
  goldens do not change.

**Non-Goals:**
- Per-class fields (behaviour bytes past +0x24): format v2.
- Live moves of gimmicks, emitters and ambient. Their live object layout
  is not mapped (follow-up). In v1 they change through tier B.
- New classes, models or geometry: other the tracker item items.
- A packaged player feature. This is a dev mod. It ships in the build, off,
  like `debug_menu`, but release notes do not advertise it.
- Saving edits back into the game files. The delta is the source; a later
  build step may bake it.

## Decisions

### D1. Two reload tiers: live move by default, stage restart for the rest
A retry reruns the setup but then restores the checkpoint. So a retry
alone shows old positions. A fresh load at a stage start takes a new
checkpoint and shows the edit.

**Tier A (live): a row that only changes pos or rot, in the enemy, item or
collectible set.** The mod:
1. writes the record's pos and rot in place (D7 keeps the original bytes);
2. moves each live object from that record:
   - an enemy whose obj+0x10 equals the record: write pos +0x48, previous
     pos +0x54, home pos +0xF0 and rot +0x6C;
   - an item slot in use (`0xB5C920[slot]`) whose +0xD is the record
     index and whose +0x2 is the record's type: write pos +0x14 and rot
     +0x20..+0x28;
3. does this from `on_frame` before `ent_enemy_update_all` runs, or at
   the frame boundary. A probe picks the slot (tasks 0.5).

A walking enemy snaps to its new home. That is wanted in a preview.

**Tier B (restart): adds, removes, any gimmick, emitter or ambient row, and
any row tier A cannot place** (no live object found, for example a dead
enemy). The rows are applied at the next area setup (D3). The "Apply and
restart stage" action (or `auto_restart = true`) starts the restart:
1. the stage switch writes, with s = `stage_current` 0xB87168 (D4);
2. after the load, the mission switch if the stage was on mission 2;
3. the teleport to the focus point.

The restart resets the stage: crystals, time stones, timer and enemies
killed. That is acceptable for a preview.

Rejected:
- **Retry plus a post-restore fix-up.** Moves would work, but adds and
  removes would not: the restore puts the checkpoint's enemy list and
  pool back over the fresh ones. Kept as a fallback (D4).
- **Hooking the checkpoint restore off.** Skipping `sub_00076030` would
  leave state the teardown cleared and the restore was meant to refill.
  There is no evidence it is safe. Fallback only.
- **Freeing game objects live.** `ent_enemy_remove` and `ent_item_free`
  mid-frame on game-owned objects race the update loops. The entity API
  frees only its own spawns, at points the game uses.

### D2. Delta format v1 is TOML, read by the toolkit's reader
- The runtime already has a TOML reader with arrays of tables, and `xbr`
  reads TOML with stdlib `tomllib`. JSON would need a new C parser and
  its tests for one file type.
- Godot has no TOML class, but the plugin writes a fixed, flat shape. A
  reader for its own output is about 60 lines of GDScript.
- No inline tables: `from` becomes `from_entry`, `from_index` and
  `from_check`.

```toml
format = "xbr-placement-delta"
version = 1
game = "blinx2"
release = "7-1"             # region-version, as the export recorded it
stage = "M21"
stage_index = 5
auto_restart = false        # tier B rows restart the stage on save

[focus]                     # optional: boot, restart and teleport land here
pos = [58.0, -90.0, -1010.0]

[[edit]]                    # move (tier A when the set allows it)
set = "enemy"
entry = 5                   # absolute table index: stage_index + layer
index = 3                   # record index in the entry
check = "fnv1a32:9c1e22d0"  # of the original record's stride bytes
pos = [55.0, -85.0, -1017.5]
rot = [0.0, 1.2, 0.0]       # only when the basis changed

[[edit]]                    # remove (tier B)
set = "item"
entry = 5
index = 12
check = "fnv1a32:0b44c1aa"
remove = true

[[edit]]                    # add by clone (tier B)
set = "enemy"
entry = 5
add = "e1"                  # the add's id, unique in the file
from_entry = 5
from_index = 3
from_check = "fnv1a32:9c1e22d0"
pos = [60.0, -85.0, -1000.0]
rot = [0.0, 0.0, 0.0]
```

Rules:
- **Frame.** pos is game-world f32 (the record's frame; the export's
  set node holds the Rx(pi)). rot is the record's radians, X applied
  first, then Y, then Z.
- **Keys.** Edits are keyed by (set, entry, index). `entry` is absolute,
  because entries are shared (Context). An entry that another stage also
  loads gets a validator warning. The edit applies wherever the entry
  loads.
- **Check.** fnv1a32 over the record's `stride` bytes. The plugin hashes
  `raw` from placements.json, and the mod hashes guest memory before any
  patch. A mismatch refuses that row only.
- **Release.** A different `game` or `release` refuses the whole file.
- **Adds** copy the class-specific bytes from the `from` record in guest
  memory. The file never carries record bytes.
- **Unknown keys and unknown versions.** A newer `version` refuses the
  file. Unknown keys at v1 are warnings, so a v1.x plugin can add fields
  that are only hints.

### D3. Applying at area setup: one code path for cold boot, restart and reload
`src/recomp_manual.c`'s `sub_000606F0` wrapper gains
`stage_edit_area_setup(0/1, stage_start)`, called after
`ent_api_area_setup`'s pre call and before its post call. The entity API's
records then see the patched tables.

- **Pre.**
  1. Revert every patch (D7).
  2. Read the stage being loaded. Tasks 0.4 confirm whether it is
     `0xB871AC` or `0xB87168` at entry.
  3. Load `<dir>/<stage>.toml` if present, and validate it (D6).
  4. Apply its rows:
     - pos and rot in place;
     - for an entry whose count changes, a mod-owned copy: header plus
       records in the `guest_alloc` block, with removes dropped, adds
       cloned at the end, and the table slot repointed.
- **Post.** Mark the tier-A rows as live-applied, so the next file change
  diffs against them.

One active delta at a time: the current stage's. Leaving the stage reverts
it at the next setup, so a shared entry never carries one stage's edit into
another stage unless that stage's own file has it.

A retry (`stage_start` = 0) reapplies the same rows. Its restore then puts
the checkpoint state back. The mod runs the tier-A live fix-up once more on
the first frame with `[0xAE46EC] == 0` after a setup, so moved enemies stand
at their new home after a retry too.

The `guest_alloc` block is sized at the first call and never freed. The mod
asks for 64 KiB: 700 enemy records, or 1,600 of the 0x28-byte sets. A delta
past that is refused, with a toast. Repointed headers stay valid after a
revert, because the table slot goes back to the original header.

### D4. Restart trigger: the stage switch first, then fallbacks
"Restart stage" writes the stage-switch set with s = `stage_current`, from
`on_frame`, only in a stage with play mode 0. It is proven for the hub to
stage 0. Probe 0.2 covers a stage to itself, for M11 1-1, M21 and one boss.

Fallbacks, in this order, if the probe hangs or loads the wrong layers:
1. The retry plus the D3 fix-up. This covers moves and gimmick edits; adds
   and removes then need fallback 2.
2. Return to the title and boot to the stage (D5). The pause menu's quit
   path is a candidate; no safe programmatic return to the title is known
   (debug-menu D2). A failure here is a reassess point.

### D5. Boot to a stage: Route B writes, Route A as fallback
`boot = "<stage>[:<mission>]"`. The stage is a name from the export
(`M21`) or a stage index. The mod maps names to indices through its table
(D8).

- Wait for PRESS START with debug_menu's check (`dbgm_at_press_start`:
  scene 0x81 or 0x9C, `[0x5EB5F4] == 0x5EB620`, state 0).
- **Route B.** Write what START, debug row 0 and the stage confirm write:
  - `0xB22E3C = 1`, `0xAE7A24 = 1`, `0xAE7A10 = 0`;
  - team `0xB21CB4 = 0`;
  - difficulty `[0x5F4718]+0x8340 = 0`;
  - `0xAE5F04 = 0`, `0xB871AC = s`, `0xAE7424 = 0xA`;
  - then `0x5EB620 = 0x13`.
  Probe 0.1 checks the fade and the load.
- **Route A, the fallback.** debug_menu's open writes, then cursor
  `0x5EB638` = the label index. The two A presses are written into the
  pad structs' edge byte (`[0xADC794] + idx*0x1E4` +0x9A, the byte
  debug_menu reads). The probe checks that the handler takes the A.
- **Mission 2.** Once `[0xAE73FC]` is set, the goal-state poke
  `[0xB8BD50] = 6`, then the A presses, as `STAGE1_2` does. Or
  `guest_call sub_000E42D0(2)`; the probe picks one.
- **Intro.** The mod cannot press START through the API.
  - The documented loop is `RECOMP_INPUT_SCRIPT=@SKIP_INTRO` next to the
    boot key; the cat preset exists.
  - The mod may write START into the same pad edge byte, if probe 0.1
    shows the movie player reads it. Otherwise it waits for PRESS START,
    about 10-20 s.
- **Focus.** After the load, the teleport (D9) to the delta's `[focus]`,
  if any.

### D6. Validation in three places, the same rules
- **Plugin (Godot):** caps per set and add-id uniqueness, before it writes.
- **`xbr extract delta-check <delta> [--export <out>]`:**
  - the schema;
  - that set, entry and index exist in `placements.json`;
  - that `check` matches the exported `raw`;
  - caps;
  - shared-entry warnings.
  It is game-agnostic Python, driven by game.toml's placement sets.
- **Runtime (toolkit `placement_delta`):** the schema, the descriptors, the
  hash against live memory, caps, and the arena size.

Caps:
- the enemy list holds 34. An entry whose count after adds would let more
  than 34 stand at once cannot be proven safe statically, so v1 refuses
  adds that take an entry's count past 34;
- the item pool has 256 slots;
- the time-record budget (D10).

### D7. Revert journal; the mod never leaves a patch it cannot undo
Before the first write to a record or a table slot, the toolkit's journal
keeps the original bytes: the stride bytes, or the 8-byte header pointer.
The mod reverts the whole journal in four cases:
- "Revert all" (action and menu row);
- the mod turned off (at the next safe frame);
- a delta that fails validation as a whole;
- every area setup's pre call (D3).

Revert writes only records and table slots, never live objects. A restart
shows the stock stage again.

### D8. Shared layer: toolkit parser, validator and applier; cat mod for everything with addresses
CLAUDE.md puts a feature in the shared layer unless it needs game
addresses.

**Toolkit, `src/enhance/placement_delta.{c,h}`:**
- `pd_parse`: TOML text to rows, through `recomp_cfg_load_string_aot`.
- `pd_validate`: rows against descriptors `{name, table_va, stride,
  pos_at, rot_at, cap}` and a memory reader.
- `pd_apply` / `pd_revert`: pos and rot writes and table redirects into a
  caller-given arena, with the journal.
- fnv1a32.
- It is pure C11 over a `(base, va)` memory view, with no guest globals,
  so a ctest drives it on a fake memory image.

**Toolkit, `src/enhance/file_watch.{c,h}`:**
- stat polls of mtime, nsec (not on Windows) and size;
- a debounce: a file counts as changed after two equal polls, so a
  half-written save is never read;
- `shader_param_kinds.c`'s watcher moves onto it.

**Cat, `stage_edit`:**
- the descriptor table, in C, with a pytest that checks it against
  `game.toml` `[[extract.placement_set]]`;
- the stage name to index table, checked against `[[extract.stage]]
  placements`;
- the area-setup calls, the live fix-ups (enemy and item layouts), the
  restart, boot and mission, teleport, and the rails.

CLI generation of the descriptor table into gen/, as for
`recomp_hook_slots.c`, waits until a second game has placement sets.
Today no other game has any, and a gen change would move every gen key.

No mod API change. Cat links the toolkit and calls these as library
functions, as `recomp_manual.c` already calls toolkit code.

### D9. Teleport: one shared helper, the game's own detach
`src/player_warp.{c,h}` takes `walls_mod.c`'s `go_to` and adds the game's
detach. `player_warp(idx, pos)` does five things:
1. `guest_call` `sub_000F1DC0` (ecx = idx) gets the object; 0 means none,
   so it stops;
2. `sub_000F4E80` (eax = obj) detaches a ride;
3. it writes pos +0xEC and previous pos +0xF8;
4. it zeroes the velocity (+0x130, +0x138, +0x140);
5. it sets state +0x34 = 0.

`walls_mod.c` calls the helper.

- It runs only from `on_frame`, in a stage, with play mode 0.
- Probe 0.3 records whether the camera snaps or lerps. If it lerps across
  the stage, the helper also does what the free camera does on landing
  (`free_camera.c`).
- In 2P, both players warp and `sub_000F1C20` runs, as the goal sequence
  does.

### D10. Time-record budget and REW rails
- The mod registers no time-record regions.
- Adds can still grow the game's use: each item spawn registers its slot
  (`sub_000BF440`, 0x6C each), and 5-1 has about 2.5 KB free. Probe 0.6
  finds the budget counter.
- After each setup, the mod reads the used bytes and shows them on its
  status panel. It toasts when the headroom is under one item slot.
- The runtime refuses item and collectible adds past the measured
  headroom, at the next setup, with a toast that names the rows.
- Edits wait while `[0xAE46EC] != 0` (REW, retry, a stage switch) and
  apply on the first frame back at 0.
- Docs say REW past the moment of an edit shows the old position on live
  objects. The records keep the edit.

### D11. Godot editor plugin, written by the export
The CLI writes `addons/xbr_placements/` into the export project:
- `plugin.cfg`, `plugin.gd`, `delta.gd` and `toml_lite.gd`. These are
  game-agnostic templates in the CLI package.
- `game.json`: the game id, release, `placement_world`, `up`, the sets
  with stride and cap, and the stages with name, index and layers. These
  come from game.toml.

It also writes `[editor_plugins] enabled=` in `project.godot`.

Export changes:
- extras gain `entry` (stage_index + layer) and `check` (fnv1a32 of raw);
- `placements.json` gains the release;
- the stage scene adds `[editable path="placements"]`, so placement nodes
  can be moved, duplicated and deleted in the editor;
- `<out>/edits/` is created and never removed by `extract_stage`.
  `write_project` keeps unknown files and the addon's state.

Plugin behaviour:
- **On scene open:** read `edits/<stage>.toml` and re-apply it to the
  nodes. Moves set transforms, removes hide the node and set meta
  `xbr_removed`, and adds duplicate the `from` node with meta
  `xbr_add = <id>`. A re-extract keeps the user's work.
- **On save (scene save, or a dock button):**
  1. For each placement node, take its transform relative to its set node.
  2. Compare the translation with the original pos within 1e-4, and the
     basis with the original basis within 1e-5. Only changed rows are
     written. rot is decoded as `(Rx(pi)⁻¹·B).get_euler(EULER_ORDER_ZYX)`.
  3. Write `edits/<stage>.toml` atomically: a temp file, then a rename.
     The game's watcher (D8) then sees one change.
- **Dock:**
  - "Set focus here" takes the editor camera's position into the game
    frame through the set node's inverse;
  - "Revert node", "Mark removed" and "Add copy";
  - a row count per set against its cap;
  - "Check" runs `xbr extract delta-check` when `xbr` is on PATH.
- The plugin never writes into `stages/`.

Tests:
- pytest for the CLI side. A synthetic placements fixture (made-up
  records, no game bytes) covers the extras, `game.json`, the editable
  line, the edits dir surviving a re-extract, and delta-check.
- A headless Godot 4.7.2 run (`--headless --script`) of the plugin's
  save and reapply over that fixture. It is skipped when the pinned Godot
  is absent.

### D12. Off is stock
- With `enable` off, init registers the callbacks dormant. The wrapper
  calls return before any read, and nothing is polled or written.
- `game.toml` `[golden] enhance_stock` lists
  `"mods.stage_edit.enable" = "off"`.
- The mod logs `[MOD stage_edit]` lines only when the logging tier allows
  it (quiet by default).

## Risks / Trade-offs

- **[Stage switch from inside a stage misbehaves for some s]** → probe 0.2
  covers three stage kinds. Then the D4 fallbacks apply. If the title
  return is also unsafe, tier B falls back to "relaunch with boot", and
  the reassess goes to the user.
- **[Records written at runtime by the game]** → probe 0.7 diffs
  0x451898-0x484158 over a played stage. A field the game writes breaks
  the hash check after play. If so, the hash covers the class dword and
  the fields from +0x24 only.
- **[Item adds overrun the time-record budget silently]** → D10. The meter
  and the refusal depend on probe 0.6. Until the counter is found, item
  adds stay off: the runtime refuses them, with a toast.
- **[Shared entries]** → an edit keyed by an absolute entry changes every
  stage that loads it. D3's one active delta and the validator's warning
  keep that visible.
- **[Live move of an item mid-pickup]** → moves wait for play mode 0. A
  slot's pickup state is not touched; only pos and rot are written.
- **[Godot basis noise]** → the plugin compares bases with a tolerance and
  writes rot only on a real change. Records whose angles have built up
  keep their stored radians unless rotated.

## Migration Plan

New and opt-in: nothing to migrate. A later v2 adds `[[edit]] field =
"0x30"`-style rows. A v1 runtime refuses a v2 file as a whole (D2).

## Open Questions

Each is closed by phase 0:
- Route B: does it boot cleanly?
- Does the mod's START or A edge-byte write register?
- The stage switch from a stage to itself.
- The stage index at setup entry.
- The live-fix-up slot.
- The time-record counter VA.
- Does anything write the records at runtime?
- Does the camera snap after a teleport?
