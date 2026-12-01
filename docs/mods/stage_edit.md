# stage_edit: placement edits in the running game

A dev mod. It reads a stage's delta file, the save of the Godot placement
editor (`xbr extract`, openspec change `oc-quick-iteration`), and shows
its edits in the running game: moved enemies, items and collectibles move
live, and the other edits apply on a stage restart. It is off by default
and changes nothing until you turn it on.

## The loop

1. Export a stage for Godot with the CLI's `extract` and open it there.
   The export's `edits/` folder is where the editor plugin saves
   (openspec change `oc-quick-iteration`, phase 3).
2. Start the game with the mod on, `dir` set to that folder, and a boot
   stage:

   ```sh
   RECOMP_STAGE_EDIT=1 \
   RECOMP_STAGE_EDIT_DIR=<export>/edits \
   RECOMP_STAGE_EDIT_BOOT=M21 \
   RECOMP_INPUT_SCRIPT=@SKIP_INTRO \
   ./blinx2
   ```

3. Move, copy or delete placement nodes in Godot and save. Within about a
   second the game shows the change:
   - a move of an enemy, an item or a collectible applies live;
   - a remove, an add, or a move in another set (gimmicks, emitters,
     ambient) waits for a restart. The status row counts the waiting rows.
     "Apply and restart stage" in the menu (or the `restart` control)
     reloads the stage, and `auto_restart = true` in the delta does it on
     every save.
4. After a restart, or at boot, the player stands at the delta's
   `[focus]` point. "Teleport to focus" (the `teleport` control) goes
   there at any time.

"Revert all" (the `revert` control) puts every table back as the game
shipped it, until the next save or setup.

## Keys

| Key | Env | Default | What it does |
|---|---|---|---|
| `mods."stage_edit.enable"` | `RECOMP_STAGE_EDIT` | `off` | Turns the mod on. |
| `mods."stage_edit.dir"` | `RECOMP_STAGE_EDIT_DIR` | `stage_edit` | The folder with the delta files, one per stage: `M21.toml`, or `S<index>.toml` for a stage with no name. |
| `mods."stage_edit.boot"` | `RECOMP_STAGE_EDIT_BOOT` | empty | `<stage>[:<mission>]`, e.g. `M21` or `M11:2`: from PRESS START, load this stage. Empty does nothing. |
| (none) | `stage_edit_trace` | 0 | Debug: log the stage indices at each setup, the moved objects and changes to the placement records, every N seconds. |

The config keys go in `config.toml` under `[mods]`, as for every mod (see
`packaging/config.default.toml`). The env var wins over the file.

## Boot and the intro

The mod cannot press START. Set `RECOMP_INPUT_SCRIPT=@SKIP_INTRO` next to
the boot key, so the input script skips the logos and the intro. Without
it, the boot waits at PRESS START (10 to 20 s) and then loads the stage.

The boot loads the stage the way the debug stage select does, on the
game's default difficulty. `:2` reaches mission 2 by the game's own goal
path once the stage plays (not tested yet).

## What a delta can do

- **Move** a record (pos, and rot when the basis changed).
- **Remove** a record.
- **Add** a copy of a record, at a new pos and rot.

Each row carries a hash of the record it was made from. A row whose hash
does not match the game's record is refused by itself; a file for another
game or release, or a newer format, is refused as a whole. Refused rows
and warnings show on the status row and in the log.

Entries are shared between stages (an area's first stage loads three
entries, the x-4 bosses take enemies from two stages back). An edit
applies wherever its entry loads, so it can show in another stage that
loads the same entry, but only while that stage's own delta has it: the
mod reverts at every setup and applies only the loading stage's file.

### Limits

- An enemy's record sets only where it spawns. An enemy that walks a
  path (M21's enemy 0) flies back to its path within a second or two,
  after a live move and after a restart alike. The path is not in the
  placement tables, so a delta cannot move it yet.
- The enemy list holds 34 enemies; a delta that would put more in one
  entry is refused.
- Items and collectibles spawn into one pool of 256 slots. The adds of
  both sets in one entry count together against it, and past it every
  add of that entry is refused.
- Added records live in a 64 KiB block of guest memory. A delta past it
  is refused. A retry with the same adds and removes lays them out again
  in the same place. A retry after you changed them puts the new copies
  after the old ones, which the checkpoint may still use, so after many
  such changes in one stage the block fills: restart the stage to empty
  it.
- Two players: the game spawns a stage's items from its two-player
  table (0x491D08) instead of the item set's 0x491C18 (team modes 0 and
  1). The editor shows one item set, and the mod carries its rows to the
  two-player list, at the load and live. On every stage but M13 the two
  tables share one list. M13's two-player list lacks the 1P list's last
  item (index 21): a move on it applies in one-player sessions only, and
  the log says "not in the 2P list ... skipped there" (a remove on it
  needs nothing there). In a two-player session on M13 the mod points the
  1P slot at the two-player copy too, so an item that respawns comes back
  from the list it spawned from. If the block has no room for the
  two-player copy, two players get the stock list, with the moves but
  without the adds and removes; the log says "two players spawn the stock
  list". The 1P slot then goes back to the stock list as well ("1P slot
  back on the stock list"), so respawn reads the list the items spawned
  from, and live moves apply to it. The status row still counts those adds
  and removes as applied, though two players do not get them; the log
  line is the record. Collectibles are the same in both
  sessions.
- The stage tail: on M23, M33, M43, M53 and M93 the game hides the last
  items of the stage's list (5, 5, 7, 8 and 2 crates) in a normal
  one-player mission (0x98E30, called by sub_00098D80). The easy missions,
  two-player co-op and VS keep them: 0xADCA48 is 1 there, set at stage
  start from the save's EASY flag (+0x8340 of [0x5F4718]). The debug
  menu's NORMAL rows clear that flag and its EASY rows set it; a stage
  started by pokes alone (`RECOMP_STAGE_EDIT_BOOT`) kept the crates in
  testing, so check the tail from the debug menu's 1P_MISSION(NORMAL)
  row (`poke 0x5eb630 0` below) or a normal story save. The mod keeps adds out of that range:
  it places them before the last stock items, so a normal mission hides
  the same crates as stock and shows the adds (the log says "adds placed
  before the last N stock items"). A remove of one of those last items is
  refused, because the game would then hide the item before it; the
  status row gives the reason. The refusal holds in every mode, also in
  2P and EASY, where nothing is hidden, since the delta does not know the
  session. A remove before them is fine. If that refusal puts the entry
  over the pool cap again, its adds are refused too.
- Live moves after a retry that changed the adds or removes use the new
  layout's copies. If an item moved live after such a retry lands on the
  wrong record, restart the stage.
- Some items in play carry no link to their record (on M23, records of
  type 0x1D). The mod finds them by the order the stage start spawned
  them in. After a retry that changed the adds or removes, that order is
  no longer known: a live move of one of them waits for a stage restart.
- Turning the mod off forgets the stage and its file. Turned on again in
  another stage, it applies that stage's file at the next load.
- Item and collectible adds grow the game's time records (REW), whose
  budget is nearly full on some stages (5-1). The status row shows the
  bytes in use. Adds past the headroom are refused at the next setup, with
  a toast that names them.

## Testing in two-player

Item edits behave differently with two players (see Limits), so test them
in a two-player session the game started itself: players 2 (0xB22E3C) and
team mode 0 or 1 (0xB21CB4).

### With a person and two pads (the retail menus)

1. Connect two pads before you start the game.
2. On the title, press START on pad 1 and choose Story Mode, then LOAD
   GAME (or SAVE GAME for a new save) and a slot.
3. Choose 2P MODE. The game sets two players, and the team mode from the
   save: 0 for Sweepers, 1 for Tom Tom.
4. In the hub, walk to the stage's gate and enter it. A new save first
   runs the CHALLENGE drill, which needs stick play.
5. In the stage, pad 2 plays the second player. Save in Godot as usual:
   live moves show at once, and the rest waits for "Apply and restart
   stage".

### With the input script (no second pad)

The input script drives pad 1 only, and the debug stage select is
reached only through pokes, as `RECOMP_STAGE_EDIT_BOOT` does. Its
2P_MISSION(NORMAL) row is the game's own code: its confirm sets players 2,
team mode 0 and 0xAE7A24. This is the route the mod's proofs use, here
for M21 (stage index 5):

```sh
RECOMP_STAGE_EDIT=1 RECOMP_STAGE_EDIT_DIR=<export>/edits \
RECOMP_STORAGE_RAM_CACHE=0 RECOMP_DEBUG=stage_edit_trace=5 \
RECOMP_INPUT_SCRIPT='SKIP_INTRO;
wait mem 0x5eb5f4 == 0x5eb620;wait mem 0x5eb620 == 0;
poke 0xb22e3c 1;poke 0xae7a10 0;poke 0x5eb630 1;poke 0x5eb620 1;
wait 4;tap A until mem 0x5eb620 == 0xb;
wait mem 0xb22e3c == 2;poke 0x5eb638 5;
wait 4;tap A until mem 0x5eb620 == 0x13;
tap A every 3 until mem 0xae7428 != 0;tap A every 3 until mem 0xae7428 != 0x3f800000' \
./blinx2
```

- Row 1 (`poke 0x5eb630 1`) is 2P_MISSION(NORMAL); row 3 is
  2P_MISSION(EASY). Rows 4 to 6 are VS (team mode 3), which spawns the
  1P list.
- `poke 0x5eb638 5` picks the stage in SELECT A STAGE; use the stage
  index, as in the delta's `stage_index`.
- Row 0 (`poke 0x5eb630 0`, then `wait mem 0xb22e3c == 1`) is
  1P_MISSION(NORMAL), the one-player route with the EASY flag clear.
- For team mode 1 (a Tom Tom stage), add `poke 0xb21cb4 1` after the
  `wait mem 0xb22e3c == 2` step.
- The last line taps A through the stage's opening dialogue until the
  stage clock (0xAE7428, a float) leaves 1.0: it reads 0 before the
  stage and 1.0 while the dialogue is up. A two-player
  stage takes no checkpoint, so do not wait for 0xAE73FC there: the mod's
  own gate uses that clock too. Tom Tom stages (M13, M23, ...) never open
  jingle_stagestart, so do not wait for it either; play starts about 20 s
  after the stage select. In one player, tap until
  `mem 0xae73fc == 1` instead.
- D3D11 frame dumps (`RECOMP_D3D11_DUMP`) keep the backbuffer's alpha,
  and some stages (M13's rain) leave most of it at 0: drop alpha before
  you look at a dump.
- The second player stands still. A second pad needs a real one (or
  `scripts/vpad.py` on Linux). The script cannot drive pad 2, so moves
  that need player 2 to act, such as player 2 picking up an item, are
  tested by a person.

## REW and retries

- Edits wait while REW, a retry or a stage switch runs, and apply on the
  first frame back in play.
- REW past the moment of an edit shows the old position on the live
  objects, because REW restores their state from before. The records keep
  the edit, and the next restart or respawn uses it.
- A retry reloads the stage from the patched records, then restores the
  checkpoint. The mod moves the edited enemies and items again after it.
- A save that only changes moves keeps the stage's adds and removes in
  force: the status row counts them as applied, not waiting.
- Turning the mod off gives the tables back on the next frame of play;
  during a load, the stage's setup does it before the game reads them.
- The RAM cache breaks REW. Set `RECOMP_STORAGE_RAM_CACHE=0` for test runs
  that use REW or a retry.

## Private data

Delta files hold only indices, hashes and positions, never record bytes,
but they are made from your own game dump and describe its stages. Like
the exports, frames and saves, keep them private: never commit or publish
them.
