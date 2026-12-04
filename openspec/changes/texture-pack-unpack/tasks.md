# Tasks

- [x] `pack.write(base=)`: unchanged payloads copied from a base pack,
      each checked against its sha256
- [x] `enhance/unpack.py`: `unpack` (decode, PNG, index, `--only`,
      `--list`, re-runs) and `repack` (untouched detection, re-encode,
      carried entries, record), `hud --import` routing
- [x] Tests (`tests/test_enhance_unpack.py`) on a synthetic v6 pack of
      every entry sort: byte-identical round trip (1 and 2 jobs, and a HUD
      pack), re-saved PNG, edits per encoding and chain, aspect refusal,
      odd blocks, `--only` and widening, lost index, changed and other
      base, `--base`, never over the base, export folder refusals, record
- [x] Docs: `docs/commands.md`, `docs/texture-pack.md`, CHANGELOG
- [x] Gates: CLI pytest, ruff check and format
- [x] Smoke round trip on a real local pack (BLiNX 2's HUD pack, scratch
      only)
- [ ] Follow-up if funded: runtime edit-pack layering (design D6)

Review fixes (review of CLI f95925e):
- [x] Repack streams edits to the spill; `imported._results` keeps a
      bounded window instead of `ex.map`'s submit-all
- [x] Unpack refuses another pack's folder before writing any PNG
- [x] Edits keep the colour under alpha 0 when it is an image
      (`keep_colour`, straight mips), as build
- [x] PNG files of carried entries named; disk need counts resized edits;
      no full re-read of the base for "nothing edited"
- [x] Docs: pack size with edits, `hud --import` help, editors that zero
      clear colour
