# Coverage residue: seed the last code, type the last bytes

## Why

After the naming push, translation coverage still found code
no function covered (6 BLiNX 2 and 5 BLiNX 1 regions) and left 0.20%
(BLiNX 2) and 1.19% (BLiNX 1) of the code sections unclassified. The goal
is full ground: every byte of each code section is translated, code not
yet seeded, typed data, padding, or an entry in a short residue list with
a reason.

## What changes

- **Seeds.** Every gap the coverage tool classifies as code becomes a
  seed in `config/seed_functions.json`, once checked: a clean decode that
  ends in ret, jmp or a fall into the next function, with no data
  opcodes. The source note gives the evidence (a jump, a CRT table dword,
  a Ghidra function start) or says no static caller was found.
- **Toolkit `tools/translation_coverage`.**
  - Typed data runs: pointer, code-pointer and function-pointer tables,
    switch index tables, float, integer, 16-bit and byte tables, CRC-32
    tables, ASCII and UTF-16 strings, fill.
  - Ghidra's data labels as a second opinion.
  - A full-image dword scan for references into what is left.
  - Function spans stop at `not_function` seeds.
  - The report gains a per-section table (each byte in one class) and a
    residue list (`--residue-md`).

## What does not change

Data classes never change gen. Seeds add functions; `gen_diff
--functions` shows no existing body changed.
