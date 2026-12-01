## Why

Original content for BLiNX 2 needs a fast edit loop: move an
enemy, an item or a gimmick, then see it in the running game in seconds,
without a rebuild, a relaunch and a walk back to the spot. Two pieces are
missing:

- a dev mod that loads a placement delta into the running game, boots
  straight to a chosen stage, and teleports the player;
- an editor that writes that delta. Godot already opens `xbr extract`'s
  export, with each placement as a node.

The research for this change (boot-stage, area-setup and modapi-godot,
2026-11-28) found every mechanism in the game and in mod API v10. Two facts
shape the design:

- the placement tables and records sit in writable, preloaded XBE `.data`
  (0x451898-0x484158), and every loader and respawn reads them again;
- the game's retry path reruns the area setup, but then restores the
  checkpoint, which puts the enemy, item and player regions back.

So a reload by retry does not show the edit by itself. This design has two
tiers: a live move, and a stage restart.

## What Changes

- **A new cat mod, `stage_edit`** (`src/stage_edit.c`, the pure part in
  `src/stage_edit_logic.c`). It is a dev tool and is off by default:
  - `mods."stage_edit.enable"` (env `RECOMP_STAGE_EDIT`), off;
  - `mods."stage_edit.dir"` (env `RECOMP_STAGE_EDIT_DIR`): the folder of
    delta files, one per stage (`<dir>/<stage>.toml`, for example
    `M21.toml`);
  - `mods."stage_edit.boot"` (env `RECOMP_STAGE_EDIT_BOOT`): a stage to
    boot into, as `<stage>[:<mission>]`, for example `M21` or `M11:2`.
- **Hot reload, tier A (live).** The mod polls the current stage's delta
  file. On a change it patches the records' pos and rot in place and moves
  the live enemies, items and collectibles that came from those records.
  Nothing reloads.
- **Hot reload, tier B (restart).** Adds, removes, and gimmick, emitter and
  ambient edits need a fresh load. "Apply and restart stage" patches the
  records, points a table entry at a mod-owned copy when the count changes,
  and restarts the stage through the game's own scene switch. Then it
  teleports the player back to the delta's focus point.
- **Boot to a stage, and teleport.** The mod waits for PRESS START. It
  writes the stage-select confirm state, and optionally switches the
  mission and teleports to the focus point. A menu row and a host action
  teleport the player to the focus point at any time.
- **Safety rails.** Each row has a hash of its original record bytes. The
  mod checks the enemy cap and the time-record budget. It writes only while
  no time control runs (REW, retry, checkpoint). It keeps the original bytes
  and offers "Revert all". It never frees a game-owned object mid-frame.
  With the mod off, it writes nothing.
- **Toolkit (shared layer):** a placement-delta reader, validator, applier
  and journal over `[[extract.placement_set]]` descriptors, and a debounced
  file watcher. Each gets a ctest. No mod API bump.
- **CLI (`xbr extract`):**
  - the placement extras gain `entry` and `check`;
  - the stage scene marks `placements` editable;
  - the export writes a Godot editor plugin (`addons/xbr_placements/`) and
    its `game.json`, and turns the plugin on;
  - deltas live in `<out>/edits/`, which a re-extract keeps;
  - a new `xbr extract delta-check` validates a delta against the export.
- **Delta format v1**: TOML, keyed by (set, entry, index), with
  game-frame pos and rot, remove, add-by-clone and focus. It holds no game
  bytes.

## Impact

- **cat:**
  - `src/stage_edit*.{c,h}`;
  - a shared player teleport helper, `src/player_warp.{c,h}`, taken from
    `walls_mod.c`'s `go_to`;
  - a third call in the `sub_000606F0` wrapper (`src/recomp_manual.c`);
  - the `src/main.c` mod table and `CMakeLists.txt`;
  - env rows (`src/env/recomp_env_game.h`, `docs/env.md`) and
    `packaging/config.default.toml` comments;
  - `game.toml`: `enhance_stock` gets `"mods.stage_edit.enable" = "off"`;
  - `scripts/test_stage_edit.py`.
- **Toolkit:**
  - `src/enhance/placement_delta.{c,h}` and `src/enhance/file_watch.{c,h}`,
    with their ctests;
  - `shader_param_kinds.c` moves to the shared watcher.
- **CLI:** `extract/placements.py`, `extract/godot.py`,
  `extract/cli.py`, a new `extract/delta.py`, the Godot addon templates,
  and their tests.
- **Goldens:** the area-setup wrapper changes what the game executes, so
  the mod-off goldens run (Metal, D3D11). The CLI and the Godot plugin
  alone skip goldens.
- Delta files and exports stay private. They hold coordinates and hashes,
  not game bytes, but they come from the user's dump.
