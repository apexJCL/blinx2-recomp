# Tasks

- [x] Probe 0x491D08 against 0x491C18 per stage (layout, counts, records,
      pool, the pick); findings in design.md *Context* and on the tracker item
- [x] `se_item_list_2p`, `se_mirror_plan`, `se_mirror_keep`,
      `se_mirror_reaches` in stage_edit_logic, with driver cases in
      scripts/test_stage_edit.py
- [x] stage_edit: plan on stock tables, mirror after apply (setup: moves,
      shared slot, M13 copy; live reload: moves), 2P slots in note_slots,
      twin writes in the 2P copy, live fix-up in 2P
- [x] 2P play gate: the stage clock 0xAE7428 (no checkpoint flag in 2P)
- [x] docs/mods/stage_edit.md: two-player section replaces "1P only"
- [x] Mac build, cat pytest + ruff
- [x] Metal goldens and the PC D3D11 golden with the mod off
- [x] PC in-game: 2P on a shared stage (M21) with move, remove and add at
      setup, live and through auto_restart; 1P regression on M21
- [x] PC in-game, M13: the setup (2P list copied, index 21 skipped there)
- [x] Review fixes: `stock2` (2P copy failed: 2P live rows left out,
      `se_item_row_acts`), the 1P slot on the 2P copy in a 2P session
      (M13 respawn), the mirror cap logged, no "skipped there" for a
      remove, an empty 1P copy is not "no arena room"
- [x] PC in-game, M13 2P setup after the fixes: the 1P slot on the 2P copy
- [x] PC in-game, M13 in play through the debug menu's 2P row (
      the tracker item was the harness, not a hang): live reload with
      keep_setup_rows on the 2P slot, fix_live on the prefix copy (item 0),
      restart, the mod off reverting the 1P slot. Not seen: a respawn
      (no taken item came back in 110 s); records spawned as pool type
      0x1C do not move live (design Risks)
- [x] the tracker item N-a: a 2P session with `stock2` points the 1P slot at the
      stock header (`stock_slot1`); its live rows act by stock index
- [x] the tracker item N-b: the fourth reader, 0x98E30 (the stage tail), in
      design.md *Context*
- [x] the tracker item N-c: D14, the tail kept last (`tail_last`,
      `se_item_tail`, `se_copy_orig`) and tail removes refused
      (`rail_item_tail`), with driver cases
- [x] docs/mods/stage_edit.md: the tail, N-a, "Testing in two-player"
- [x] PC in-game, the tracker item: M23 1P with an add and a remove (tail kept),
      a tail remove refused; 2P on M21 through the debug menu's
      2P_MISSION(NORMAL) row; 1P regression; PC D3D11 golden mod off
- [x] the tracker item: D15, live moves of holders (type 0x1C) and of records
      without an index (spawn serials), with driver cases; the limit
      dropped from docs/mods/stage_edit.md; PC in-game on M23 1P (an
      index 0-11 item) and M13 (6-21); PC D3D11 golden mod off
