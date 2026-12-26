# Tasks

- [x] 1.1 CLI derive_names: strings, thunk, alias, wrap, table, cross (+ call-sequence)
- [x] 1.2 CLI `derive` command, `[pipeline] derived_symbols`, docs, tests
- [x] 2.1 BLiNX 1 and 2: `config/symbols.derived.toml`, game.toml key, test_symbols tier rules
- [x] 2.2 First hand batch (string-evident functions: 37 here, 19 in BLiNX 1)
- [x] 3.1 Regenerate both games; gen_diff renames only
- [x] 3.2 Metal golden attract per game (pass, both); build-all
- [x] 4.1 Findings: numbers per lever and tier, route for the rest

## Follow-ups (for TASKS.md)

- **More hand batches.** The rest of the string review (sound banks,
  HUD screens, CRI header probes), then the hottest unnamed functions and
  the callers of named leaves; each name also reaches its thunks, entries
  and wrappers and the other game through `derive`.
- **derive in the game tests.** `derive --check` needs both games'
  analyses, so it is not in `scripts/test_symbols.py`; rerun
  `./blinx2 derive --peer ../blinx` (and the reverse) after any map change.
- **Not built:** callback registration names (noisy) and single-caller
  `<caller>_part` names (539 here, 148 in BLiNX 1; relational only).
- **derive --check in CI.** Wire it where both games' analyses exist (a
  CI job or the round sweep), so a stale derived file fails a gate.
- **Alias noise.** The alias pass inherits analyzer noise: BLiNX 1
  `gfx_sys_textures_load` (0x8FCD0, 79 instructions) holds 46 tail-jump
  entries, nearly one per instruction, and two BLiNX 2 entries sit a byte
  apart. Skip parents with more than a few entries, or find why the
  disassembler makes them (toolkit analysis).
- **recomp_names.h says "sure".** `names.game_rows` writes the address
  verdict "sure" for a likely hand name; carry the tier into that comment
  so it never reads as certain.
