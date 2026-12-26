# Tasks

- [x] 1.1 Check and seed the code regions (both games); gen_diff additions only
- [x] 1.2 Cap function spans at not_function starts in coverage
- [x] 2.1 Typed data detectors, references, Ghidra labels, per-section table, residue list
- [x] 2.2 Tests for each detector
- [x] 3.1 Mac builds, Metal goldens (both), pytest and ruff (cat, blinx), toolkit tests

## Follow-ups (for TASKS.md)

- **Seed the four split-prone x87 tails** (D6): BLiNX 2 0x002DA61D,
  0x002DAA29 and BLiNX 1 0x0012B9B5, 0x0012BD5D. Needs the analysis to
  take a jump into a body as a label, not a new function.
- [x] **Suspect lifts with data opcodes** (closed by fix/data-runs-not-code,
  the toolkit's gap-prologue owner check and not_function aliases):
  BLiNX 2 sub_0001CE6A, sub_001BFA02 and sub_0001DA42 were switch tables
  after their owner's ret and left the function list (8 runs in all, plus
  3 D3DX table aliases seeded not_function; gen diff 11 lost, 0 changed);
  the unresolved stub 0x0001CE4D went with them. sub_0029E2D4 is real XDK
  code (XapiChangeCodeSelectorLimit) and stays. BLiNX 1 lost 3 runs of the
  same shape (0x00071EDE, 0x000BE37E, 0x000D2E6E) and its stub 0x000BE37B;
  its two suspects are unchanged.
- **Coverage in the CLI**: `<game> coverage` could run the toolkit tool
  with the game's seeds and the Ghidra export, so the numbers are one
  command away.
- **Sweep unknown runs for code before typing them.** segment() types
  a gap that classify() rejected as code as a whole. A gap of data then
  code (or code then data) never gets its code part swept; sweep each
  unexplained run for code first.
- **Translated by instruction extent, not span.** "translated" counts
  each lifted function's [start, end) span. 297 of 391 sampled functions
  have spans more than 16x their instruction count (alias closures, data
  after a ret), and about 238 bytes at 0x330074-0x330162 are still
  overclaimed. Count the bytes of the instructions gen lifts instead.
- **tools/translation_coverage in the toolkit's pytest gate.** The
  workspace gate runs `pytest tools/recomp tools/disasm`, which misses
  it; add `tools/translation_coverage` to the gate (CLAUDE.md, the
  toolkit's CI).
