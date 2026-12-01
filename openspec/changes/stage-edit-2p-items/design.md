# Design: stage_edit two-player items

Follows openspec/changes/oc-quick-iteration (decisions D1-D12); this change
adds D13.

## Context (probe, 2026-11-28)

From game_files/default.xbe and the lift of `stage_item_setup` (0x783B0),
`sub_00078650` and `sub_00091F10`:

- 0x491D08 has the item set's shape: 60 u32 slots to `{count, records}`
  headers, records 0x28 bytes. Its items spawn through `ent_item_spawn`
  into the same 256 slots at 0xB22E68.
- The pick (0x7845D, and 0x789CB in sub_00078650's model marks): 0x491D08
  when 0xB22E3C == 2 and 0xB21CB4 is 0 or 1, else 0x491C18. With team mode
  2 or more the 1P slot is read and the loop skips the records outside
  M64. The hub drills read 0x492968 in either case.
- Per stage (items in both lists):

  | stage | 1P header | 2P header | records 1P / 2P |
  |---|---|---|---|
  | M11 M14 M21 M23 M31 M33 M41 M43 M44 M51 M53 M61 M64 M91 M93 | same pointer | same pointer | equal |
  | M13 (2) | 0x458380 | 0x451BE0 | 22 / 21, 2P = 1P records 0-20 byte for byte |

- pd_apply writes moves in the records in place and copies an entry with
  removes or adds, repointing its slot. Before this change 2P therefore
  saw moves on shared stages, but no removes or adds.
- `sub_00091F10` (an item's respawn) reads `0x491C18[stage_current]` by the
  slot's +0xD index whatever the player count. The stock indices agree
  between the lists, since M13's 2P list is a prefix of its 1P list.
- A fourth reader (review N-b): `0x98E30`, called through
  `sub_00098D80` from 0x785B5 at the end of `stage_item_setup`. It runs
  when 0xEC4CF8 == 0, not (0xEC4CE0 and 0xB87168 == 0xB871AC), 0xADCA48
  != 1 and 0xB87168 in 7..42. A switch (bytes 0x98E04[stage − 7], jump
  table 0x98DF0) gives a count N on five stages only: 7 (M23) 5, 12 (M33)
  5, 17 (M43) 7, 22 (M53) 8, 42 (M93) 2. 0x98E30 makes the same list
  pick as 0x7845D, takes base = max(count − N, 0) and, for each i < N,
  frees the first pool slot whose +0xD index (8-bit) is base + i (byte 0
  cleared, 0x163080, 0xB5C918 decremented). Those last records are
  crates (types 0x53 and 0x54, model `h_b2_baz`) on all five stages, and
  their 2P slot is the 1P header. `sub_000606F0` sets 0xADCA48 to 1 for
  team mode ≥ 2 (VS), for 2 players with team mode 0 or 1, and for the
  drill flag; otherwise it copies the save's easy flag (byte +0x8340,
  set by the EASY mission rows). So the tail is extra crates for the easy
  missions, 2P co-op and VS, and a normal 1P mission hides them. A 2P
  co-op session never runs the hide.

## D13. The 2P list mirrors the item set

The delta names only the item set; the mod carries its rows to the 2P list
of each entry they name. `se_mirror_plan` reads, on stock tables:

- **none:** the 2P slot is null. 2P spawns no items there, and live item
  rows are skipped in 2P.
- **shared:** the 2P slot holds the 1P header. Moves are already in the
  shared records. When the setup repoints the 1P slot to a copy, the 2P
  slot follows it to the same copy (journalled).
- **prefix:** its own list, whose n2 records equal the 1P list's first n2.
  An applied move on index < n2 is written into the 2P record too
  (journalled), at the setup and at a live reload. When the 1P entry was
  copied, the 2P copy is the 1P copy less the kept records at index ≥ n2
  (`se_mirror_keep`): kept records are in ascending order, so every
  record the 2P list keeps sits at the same position in both copies, and
  the adds follow. The 2P copy goes into the mod's arena after the 1P
  copies (the retry layout mark covers it) and the 2P slot points at it
  (journalled). Moves on index ≥ n2 are skipped there, with a log line
  (a remove there needs nothing). An add is a new record, so the 2P copy
  takes it even when its source is past n2. When the session spawns the
  2P list (`se_item_list_2p` at the setup), the 1P slot points at the 2P
  copy as well (journalled, recorded by `note_slots`): respawn reads the
  1P slot by the spawned index, and past a dropped record (M13's 21) the
  two copies differ in position. When the 1P entry was copied but the 2P
  copy failed (no arena room, no copy noted), the entry's `stock2` flag
  is set at the setup and kept by live reloads. In a 2P session the setup
  then points the 1P slot back at the stock 1P header (journalled,
  recorded by `note_slots`; the tracker item N-a): respawn reads it by the
  spawned index, which is a stock index there, and the stock records
  carry the moves (pd_apply writes them in place, and the prefix's own
  records get them from the mirror). `fix_live` then acts on that entry's
  rows by stock index, with no copy twin (`se_item_row_acts`). Before
  the tracker item those rows were left out and respawn read the copy, whose
  positions name other records past a remove.
- **other:** a distinct list that is not a prefix. Left stock, logged. No
  stage has one in this release.

The live tier (`fix_live`) follows the game's pick (`se_item_list_2p`):
with the 2P list in use, an item row whose record the 2P list lacks is
skipped, since its index may name another slot there; the rest match by
type and index as in 1P. A twin write into the 1P copy is mirrored into
the 2P copy. Collectibles (0x491DF8) are read in both sessions and move
live as in 1P.

The mod's play gate (live tier, boot, restart, trace) read 0xAE73FC, the
checkpoint flag, which `stage_checkpoint_take` sets once a 1P stage's
opening ends. A 2P stage takes no checkpoint: in probe gate-2p the flag
stayed 0 for a minute of split-screen play, so nothing live ran. The
stage clock 0xAE7428 (frames) holds 1 through a 1P opening and starts
counting in the frame the flag sets (probe gate-1p); in 2P it counts from
the load. `se_playing` keeps the flag for one player and takes the clock
past 1 for two.

`note_slots` also records the 2P slots, so a live reload that keeps the
setup's load rows points them at the same copies again (D3, D7).

## D14. The stage tail stays last (review N-c)

`copy_entry` (placement_delta.c) lays a copy out as the kept records in
order, then the adds. On a tail stage that puts the adds in the range
0x98E30 frees in a normal 1P mission, and moves stock crates out of it:
the adds vanish and crates the stock game hides appear.

- **Adds:** after the full apply, `note_copies` records each copy's adds
  (`se_copy.n_adds`), and `tail_last` moves the last N kept records past
  the adds in the arena copy, when those N are the stock tail
  (`se_item_tail`), and sets `se_copy.tail`. `se_kept_pos` and
  `se_copy_orig` map positions in that order, so live moves, twins and
  `se_mirror_keep` follow it. A retry with the same layout rewrites the
  copy and rotates it again.
- **Removes:** a remove of a tail record would shift the record before
  it into the range, so the game would hide that one instead. The rail
  `rail_item_tail` refuses it at the setup (on stock tables), with the
  reason on the status row. A remove before the tail shifts nothing into
  it, since the range counts from the end.
- **Moves** stay in place and keep their index.
- **When the game hides it:** sub_000606F0 sets 0xADCA48 at stage start:
  1 in two-player co-op and VS, else the save's EASY flag (+0x8340 of
  [0x5F4718]), which the debug menu's confirm (0x15695) clears for rows
  0 and 1 (NORMAL) and sets for rows 2 and 3 (EASY). Route B never runs
  that confirm and its stages kept the crates on the PC, so the tail is
  proven from row 0 (`notes/ITEM`, M23: 85 live slots, the add at
  index 22, 23-27 freed; stock frees the same 23-27).
- **One rotation per apply:** `note_copies` sees an entry once for each
  of its applied rows; it notes the copy once (`seen[]`), else a second
  `tail_last` would turn the records again (seen on the PC: the log line
  twice and the crates out of place).

The other choice, refusing every add on a tail stage, would leave five
stages without item adds, for a range that only a normal 1P mission
hides. Keeping the tail last is game logic (the stage numbers, the
crates), so it lives in the game mod, not the toolkit's copy_entry.

## D15. Live item moves follow holders and spawn serials

`se_fix_items` matched a pool slot on the record's class at +2 and its
index at +0xD. The code says why that missed M13 6-21 and M23 0-11:

- **Holders:** outside team modes 3 and up, `ent_item_spawn` turns
  classes 0x50, 0x51, 0x53, 0x55-0x57, 0x5C and 0x5D into type 0x1C and
  keeps the class at +8 (switch 0x79A88 at 0x79862). Class 0x1D keeps its
  type.
- **No index:** the spawn writes +0xD = 0xFF. The setup's item loop
  (0x78529) writes the list position there only when `sub_00092180`
  (type, +8) is true, the test the respawn `sub_00091F10` uses too: a
  holder of 0x23, 0x53, 0x57, 0x5C or 0x5D, or 0x1A-0x21 but 0x1D, 0x54,
  0x73. The collectible loop writes it only for the time stones
  (0x2A-0x35). So 0x1D (M23 1, 2, 3, 5), the other holders, and coins
  and medals carry no link to their record at all.
- **The serial:** the setup starts with `sub_00078350`, which clears the
  pool and sets the spawn serial 0xB2A744 to 0. The item loop then
  spawns one slot per record it does not skip, in order, and the
  collectible loop goes on from there; nothing between them spawns, and
  the slot keeps the serial's low half at +0xE.

So the match is now: the slot is the record's class or a holder of it,
and its +0xD is the list position (the game's own link, which a respawn
copies) or its +0xE is the serial the last setup gave that position.
`note_spawned` computes those serials at the setup's post hook, on or
off, from the lists the setup read (the 2P item list by
`se_item_list_2p`, the collectibles), with the loops' skip rule
(`se_setup_spawns`: M64 all; none in team mode 2 and up or with
0xB21C9C set; M14 with team mode 0 only class 0x23). The hub drills read
other lists, so they get none. The tail (0x98E30) frees by +0xD after the
item loop, so freed slots are just unused and serials stand (D14 is
untouched). Respawns get new serials, but they only exist for types with
an index, which still match.

Three edges keep a serial from naming the wrong slot (review of 4f0940c4):

- **Wrap:** +0xE holds the low half of a 32-bit serial, so once the
  serial passed the snapshot's value + 0xFFFF a later spawn may carry the
  same low half; then no serial is used (`se_live_serial`).
- **Full pool:** `ent_item_spawn` gives up on a full pool before it takes
  a serial (0x7963C), so `se_setup_serials` names no record from 256
  serials on. The items free nothing, so that is exact for them; the
  collectibles come after the tail freed some, and which of the rest
  spawned is not known, so none is named.
- **Retry:** a retry (`stage_start` 0) keeps the start's table. If the
  lists now give another one (a live reload changed the adds or removes
  in between), it is not known which one the pool holds, so serials stay
  off until the next stage start, and the trace says so. Items with an
  index still move.

`se_setup_lists` holds the setup's pick of the two lists and
`se_setup_snapshot` their serials, so the driver covers both.

A pool slot keeps no pointer to its record (the spawn takes the record's
pos and rot by pointer and copies them through a per-type offset, so a
match on the slot's pos would not hold either). A hook on
`ent_item_spawn` would see the record pointer, but costs a regenerated
build and a dispatch on every projectile; the serial needs neither.

### Why not a separate set

On 15 stages 0x491D08[s] and 0x491C18[s] are one header. An `item2p` set
would show those records twice in Godot, and a move in either set would
write the same bytes: two sets would own one record, against D7's journal
(first bytes win) and pd_validate's duplicate-row check. One set mirrored
by the mod needs no export, CLI or toolkit change and no pin move.

## Risks

- Respawn in 2P on M13: `sub_00091F10` reads the 1P slot by the spawned
  index. With record 21 kept and adds, the 1P copy holds an add one
  position later than the 2P copy, so the setup points the 1P slot at
  the 2P copy in a 2P session. In play on the PC (2P through
  the debug menu): the slot reads the copy, live reloads and a restart
  keep it, and the mod turned off puts back the stock header
  (0x491C20 = 0x458380, "reverted 11 writes"). A respawn itself was not
  seen: an item taken at the spawn (M13 item 0) did not come back within
  110 s, so the respawn read stays proven by the code only.
- The tail rule reads the game's hide as of this release: a stage that
  passes another count would need its row in `se_item_tail`.
- The pool rail counts the 1P adds. The 2P list holds at most as many
  records, so it stays conservative. The time-record rail (D10) charges
  `SE_TR_ITEM_SLOT` bytes per add; that a 2P session costs the same per
  item is unverified (the used bytes are measured live, so the room is
  real).
- Live moves of items without an index follow the setup's serials (D15).
  A spawn the setup's code does not show (another caller of
  `ent_item_spawn` inside the setup) would shift them. The trace's
  `trace spawned` line gives the count, and the serial after the setup
  (`serial now`) is at least that: spawns after the setup's lists only
  add to it. Only a serial lower than the count means a skip the code
  does not show.
