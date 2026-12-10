## Setup

| Repo | Worktree | Branch | Base |
|---|---|---|---|
| cat | `wt/ITEM/cat` | `feat/oc-quick-iteration` | `main` |
| toolkit | `wt/ITEM/xboxrecomp` | `feat/placement-delta` | `posix-host/portability` |
| CLI | `wt/ITEM/xboxrecomp-cli` | `feat/godot-placement-editor` | `main` |

- Runs go under `xbox-recomp/runs/oc-quick-iteration/`.
- Builds and runs follow CLAUDE.md's host rules: the PC when it is up, the
  Mac under `lockf -t 3600 ~/.recomp-mac.lock` with
  `SDL_AUDIODRIVER=dummy`, and `RECOMP_STORAGE_RAM_CACHE=0` for any run
  that uses REW or a retry.
- The tracker item (mod, phases 0-2 and 4) and the tracker item (editor,
  phase 3), under epic the tracker item.

## 0. Probe (one short run set; findings)

Do this before any implementation. A failed item is a reassess point for
the orchestrator, not a workaround.

- [x] 0.1 **Route B boot.** At PRESS START, write the D5 set, then
  `0x5EB620 = 0x13`, for stage 0 and stage 5. Record whether it fades out
  and loads the stage, and which layers loaded.
  - Also: does a START edge-byte write skip the intro movies, and does an
    A edge-byte write drive SELECT A STAGE (Route A)?
  - Verdict (p02 to p06): stage 5 (M21) and stage 20 (5-1) fade out and
    load, and play starts after the stage dialogue. Stage 0 and the Route
    A edge-byte writes were not run.
- [x] 0.2 **Stage switch to itself.** From inside M11 1-1, M21 and the
  1-4 boss, write the stage-switch set with s = `stage_current`.
  - Record that it loads, the layers, the checkpoint, and the time it
    takes.
  - Also run a retry by `[0xAE46EC] = 4` (with the game's
    `sub_00044180` and `sub_0005E4C0` first) and time it.
  - Verdict (p04, M21 only): the switch loads the stage itself in 331
    frames (11 s) and play starts; the M11 and 1-4 cases were not run.
- [x] 0.3 **Teleport.** Run D9's sequence on M21, to a far point. Record
  whether the camera snaps, lerps or breaks, and whether collision holds
  on landing.
  - Verdict (p04), partial: the warp puts player 0 at the focus, near
    (60, -90, -1000) and far (931, -380, -408), and the player moves on
    from there; the next dumped frame shows the camera behind the player
    (`D:\bench\archive\ITEM/p04/`). Landing collision at the far point was not
    checked: the focus there is in the air.
- [x] 0.4 **Stage index at setup entry.** Log `0xB871AC` and `0xB87168`
  at the wrapper's pre call for a stage start, a retry and a switch.
  - Verdict (p04): at the pre call `0xB871AC` holds the new stage for a
    stage start (5, with `0xB87168` 0) and a switch (5 and 5). The mod
    reads `0xB871AC`. The retry case was not run.
- [x] 0.5 **Live fix-up slot.** Move one enemy and one item live, from
  `on_frame`. Check that the enemy stays at its new home. Check that a
  respawn uses the patched record.
  - Verdict (p04): the live move on `on_frame` moves the record, the
    enemy and the item. M21's enemy 0 walks a path and flies back to it
    within two seconds, after a live move and after a restart alike, so
    an enemy edit moves its spawn, not its path. Enemy +0xF0 is not a
    home (the game sets its x to 0); the mod no longer writes it.
- [x] 0.6 **Time-record counter.** Find the VA of the used-bytes counter,
  or the per-region table, in `sub_001A8CF0`'s registration. Check it
  reads 89,650 on 5-1.
  - Verdict (p05, 5-1): `[0xDDD198]` frame +0xC is the region count and
    +0x10 the used bytes; 5-1 reads 9 regions and 89,650 bytes.
- [x] 0.7 **Records written at runtime.** Diff 0x451898-0x484158 at
  stage start and after two minutes of play, with REW, on M21 and 5-1.
  - Verdict (p04 and p06 on M21, p05 on 5-1, REW requested in p05 and
    p06): 0 bytes of the records changed in two to three minutes of
    play. The only changes seen were the mod's own live writes.
- [x] 0.8 Post the probe verdicts to the tracker item. If 0.1 and 0.2 both fail,
  or 0.7 shows the records are rewritten, stop and reassess.

## 1. Toolkit (wt/ITEM/xboxrecomp)

- [x] 1.1 `src/enhance/file_watch.{c,h}`: stat poll (mtime, nsec off
  Windows, size), the two-poll debounce. `tests/test_file_watch.c`.
- [x] 1.2 Move `shader_param_kinds.c`'s watcher onto `file_watch`, with
  behaviour unchanged.
- [x] 1.3 `src/enhance/placement_delta.{c,h}`:
  - `pd_parse` (on `recomp_cfg_load_string_aot`; check that `[focus]`
    and `[[edit]]` load together, and extend the reader with its ctest if
    not);
  - descriptors and `pd_validate`;
  - fnv1a32;
  - `pd_apply` (pos and rot, table redirect into a caller arena) and
    `pd_revert`, with the journal.
- [x] 1.4 `tests/test_placement_delta.c` on a fake memory image. Cases:
  - move;
  - remove;
  - add-clone;
  - a bad hash refuses one row;
  - a wrong release refuses the file;
  - a v2 file is refused;
  - an unknown key is a warning;
  - arena full;
  - cap;
  - revert restores the image byte for byte;
  - reapply after revert gives the same bytes.
- [x] 1.5 `docs/` entry for the two helpers. `tests/posix_ctest.sh
  build/posix-ctest` 0 FAIL, and the Mac build.

## 2. Cat mod (wt/ITEM/cat)

- [x] 2.1 `src/player_warp.{c,h}` (D9). `walls_mod.c` moves onto it.
- [x] 2.2 `src/stage_edit_logic.{c,h}`, pure C:
  - the descriptor table and the stage name/index table;
  - the tier choice per row (D1);
  - the boot string parse;
  - the safe-frame tests (stage scene, play mode 0, PRESS START);
  - the Route B and stage-switch write lists.
- [x] 2.3 `src/stage_edit.{c,h}`:
  - descriptor: `enable`, `dir`, `boot`, and the controls `teleport`,
    `restart` and `revert`;
  - menu rows: status (file, rows applied, refused, budget), "Apply and
    restart stage", "Teleport to focus", "Revert all";
  - `on_frame`: watch, tier A apply and fix-up, the post-setup fix-up,
    the boot state machine, and the queued actions;
  - `stage_edit_area_setup(0/1, stage_start)` (D3);
  - the budget meter (D10).
- [x] 2.4 `src/recomp_manual.c` wrapper call; `src/main.c` mod table;
  `CMakeLists.txt`.
- [x] 2.5 Env rows `RECOMP_STAGE_EDIT`, `RECOMP_STAGE_EDIT_DIR` and
  `RECOMP_STAGE_EDIT_BOOT` (`src/env/recomp_env_game.h`, `docs/env.md`);
  commented keys in `packaging/config.default.toml`; `game.toml`
  `enhance_stock`.
- [x] 2.6 `scripts/test_stage_edit.py`:
  - the logic under cc;
  - the descriptor and stage tables against `game.toml`;
  - boot-string cases;
  - tier choice.
- [x] 2.7 `docs/mods/stage_edit.md`: the loop (Godot, save, see), the keys,
  the `@SKIP_INTRO` pairing, the REW caveat and the private-data note.

## 3. CLI and Godot plugin (wt/ITEM/xboxrecomp-cli)

- [ ] 3.1 `extract/placements.py`: extras `entry` and `check`;
  `placements.json` release.
- [ ] 3.2 `extract/godot.py`:
  - `[editable path="placements"]`;
  - write the `addons/xbr_placements/` templates and `game.json`;
  - `[editor_plugins]` in `project.godot`;
  - `<out>/edits/` kept by `extract_stage` and `write_project`.
- [ ] 3.3 Addon templates: `plugin.cfg`, `plugin.gd` (dock, scene-open
  reapply, save), `delta.gd` (basis compare, euler ZYX decode, focus),
  `toml_lite.gd` (reads and writes the v1 shape only).
- [ ] 3.4 `extract/delta.py` and `xbr extract delta-check` (D6), on
  stdlib `tomllib`.
- [ ] 3.5 Tests:
  - pytest on a synthetic fixture: extras, `game.json`, the editable line,
    edits surviving a re-extract, and delta-check (good, bad hash, wrong
    release, cap, shared-entry warning);
  - a headless Godot 4.7.2 save and reapply test, skipped without Godot.
- [ ] 3.6 README entry for `delta-check` and the plugin (CLI README
  style). `uv run pytest tests`, ruff check and format.

## 4. End to end and gates

- [ ] 4.1 Godot on an M21 export: move an enemy, an item and a time
  stone, then save. The running game (mod on, `dir` = `<out>/edits`)
  shows them live within 2 s (frames in `runs/oc-quick-iteration/`).
- [ ] 4.2 Add an enemy copy, remove an item and move a gimmick, then
  "Apply and restart stage". After the load, all three show, and the
  player stands at the focus point.
- [ ] 4.3 Boot: `RECOMP_STAGE_EDIT_BOOT=M21` and `M11:2` (with
  `RECOMP_INPUT_SCRIPT=@SKIP_INTRO`) land in the stage and mission, at the
  focus point.
- [ ] 4.4 Rails:
  - a hand-broken hash is refused alone;
  - a wrong release refuses the file;
  - edits made during REW wait for play mode 0;
  - "Revert all" plus a restart shows the stock stage;
  - turning the mod off reverts.
- [ ] 4.5 Mod off: no `[MOD stage_edit]` write lines; the describe dump
  lists the mod.
- [ ] 4.6 Gates:
  - cat: Mac build, `uv run pytest scripts`, ruff;
  - toolkit: ctests 0 FAIL, then `sh notes/build-all.sh` with
    `TOOLKIT=wt/ITEM/xboxrecomp`;
  - CLI: pytest and ruff;
  - goldens with the mod off and `RECOMP_MENU=0`: Metal, and D3D11 on the
    PC (native Windows, or the Linux/Proton host when it is up on Linux).
- [ ] 4.7 Follow-ups filed:
  - map the gimmick, emitter and ambient live layouts (for tier A);
  - format v2 (per-class fields);
  - CLI-generated descriptors once a second game has placement sets;
  - the enemy cap measured per stage.
