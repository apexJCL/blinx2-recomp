# Tasks

- [x] 1.1 Harvest the note-described functions into cat's symbols.toml
- [x] 1.2 BLiNX 1 symbols.toml, `[pipeline] symbols`, test_symbols.py
- [x] 2.1 ImportSymbolMap.java to the toolkit, reading names.toml too
- [x] 2.2 naming_project.py; projects for both games
- [x] 3.1 cross_match.py with confidences; apply high, list medium
- [x] 4.1 SDK signature source: what is needed, from where
- [x] 5.1 Hottest-100 names (profile), time allowing
- [x] 6.1 Regenerate both games; gen diff is identifiers and comments only
  (plus the coverage seeds' new bodies and the two dropped XGRPH lifts)
- [x] 6.2 Mac builds, Metal goldens, pytest and ruff (cat, blinx, toolkit)
- [x] 6.3 port_map.py before and after
- [x] 7.1 Review fixes: filler and jump-table rules (D5), seed wording,
  mid-function entries (D5), suspect lifts (D6), CLI baseline (D7)

## Follow-ups (for TASKS.md)

- **guest_func_for to the toolkit.** The crash handler's guest frame
  namer (`recomp_lookup` plus `host_symbol_for`) is copied verbatim into
  cat `src/main.c` and blinx `src/main.c`. It needs no game address: move
  it to the toolkit's crash report so every game names guest frames, and
  drop both copies.
- **cat's host-name hook to the CLI.** `scripts/host_reserved_names.py`
  (a names hook on the tools' Python) renames clashing Ghidra names; the
  CLI could run the same rename in process after merge_names with its
  `HOST_RESERVED` and the host's libc exports, so no game carries it.
- **Tail-jump alias spans past not_function starts.** Analysis gave
  sub_0033006F a tail-jump alias span (0x0033006F to 0x0033131D) that took
  in the bytes of the dropped sub_00330162, so translation coverage counts
  ~4.5 KB of data as translated. Cap an alias span's end at the next
  not_function start, or have coverage subtract not_function ranges.
- **Seed the remaining code candidates.** 6 BLiNX 2 and 5 BLiNX 1 gaps
  still classify as code (`notes/ITEM-naming/cov-seeds-*-review.json`).
  Seed them for the full-coverage goal, with a gen diff and the goldens.
- **Vendor the reserved-name baseline into blinx's test.**
  `test_no_reserved_names` only adds the CLI's `HOST_RESERVED` when a CLI
  checkout sits next to the repo, so public CI checks less. Consider a
  copy of the baseline in the test, checked against the CLI's when one is
  there.
