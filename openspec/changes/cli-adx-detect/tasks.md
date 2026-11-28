# Tasks

- [x] CLI: `adx.py` (scan, record, describe, notice, header, doc, CMake
      text, toolkit gap), `xbe.headers`
- [x] `new`: header, CMake patch, `env_header`, `docs/env.md`, summary,
      toolkit-gap notes
- [x] `analyze`: `middleware.json`, the notice, `[pipeline] adx_notice`
- [x] Tests on synthetic XBE bytes only: detection, no detection, a
      truncated section, the rows, the notice text, the toolkit gap, `new`
      with and without ADX, `analyze` with one row, with neither and with the
      opt-out, the real template patch
- [x] Detection on the eight dumps (D1 table)
- [x] Docs: CLI README, `docs/porting.md#cri-adx`, `docs/manifest.md`,
      `docs/commands.md`, CHANGELOG; cat `docs/env.md` note
- [x] Gates: CLI pytest, ruff check and format; cat pytest and ruff

Review fixes (review of CLI fd9ea37, cat a0c1680d):
- [x] The notice only for a game with neither row (either row is a choice)
- [x] Sections read in pieces: a corrupt raw size reads no more than the
      file, named truncated
- [x] The header comment names both kinds of evidence; `defaults_rows`
      says commented-out rows count
- [x] The finding wrapped at 78 columns; a test with many sections
- [x] Real-template tests against the main toolkit checkout
- [x] README rows trimmed; detail in `docs/porting.md#cri-adx`

- [ ] Follow-up at each game's CLI pin move: BLiNX 1, BLiNX 2 and JSRF set
      `[pipeline] adx_notice = false`
