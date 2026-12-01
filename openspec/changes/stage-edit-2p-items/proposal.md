# stage_edit: two-player item placements

## Why

Item edits from the stage editor reached one-player sessions only. With two
players (0xB22E3C == 2, team mode 0xB21CB4 0 or 1) `stage_item_setup`
spawns a stage's items from 0x491D08[s] instead of the item set's
0x491C18[s]. Moves showed, because the two slots share their records on
most stages, but removes and adds did not: the mod repointed only the 1P
slot. The live fix-up was turned off in 2P for that reason.

## What changes

- **cat mod only.** The toolkit's placement_delta, the CLI, the Godot
  editor and game.toml do not change: Godot keeps one item set, and no pin
  move is needed.
- **Shared slot.** When 0x491D08[s] holds the stock 1P header (15 of the 16
  stages with items) and a setup repoints 0x491C18[s] to a copy, the mod
  repoints 0x491D08[s] to the same copy, through the journal.
- **Own list (M13).** M13's 2P list is the 1P list less its last record
  (21 of 22, byte for byte). The mod mirrors the item rows onto it: moves
  go into its own records, and an entry the 1P side copied gets a 2P copy
  of its own, filtered from the 1P copy. A row on a record the 2P list
  lacks (index 21) is skipped there, with a log line.
- **Live tier in 2P.** The live fix-up runs with two players again: items
  and collectibles by type and index, as in 1P, except item rows the 2P
  list lacks.
- **Off stays stock.** Every write is journalled, so a revert, a setup and
  turning the mod off undo them.

## Not in scope

- A separate `item2p` placement set in the export or the editor: on 15
  stages it would show the same records twice, and two sets would own one
  record.
- The pool cap: a session spawns one of the two lists, and the 2P list
  never holds more than the 1P list, so the 1P checks cover it.
