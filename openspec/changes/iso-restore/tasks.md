# Tasks

- [x] CLI: `disc.py` (config, archive choice, unpack, checks, consumer,
      cleanup, PC leg), `disc` in `main.py`'s command table, `[disc]` known
      to benchdb's config loader
- [x] Tests on a fake source: `.iso` copies (no 7-Zip needed), 7z archives
      made by the test (skipped without 7-Zip), CRC failure, wrong title,
      ambiguous and missing archives, config errors, the disk floor,
      cleanup on failure and on a consumer's non-zero exit, `--import
      check`, `{disc}` and `$XBR_DISC`, the PC leg's command line
- [x] Docs: `docs/commands.md`, README table, top-level help, CHANGELOG
- [x] Gates: CLI pytest, ruff check and format, audit grep of the diff
      (host names, private paths, the personal email), noreply identity
- [x] cat: a note in `scripts/xemu_ref.py`'s docstring on fetching the
      disc with `disc run` (no doc in `docs/` names `xemu_ref.py`)
- [x] Review fixes ("fix first"): SIGTERM/SIGHUP unwind and the
      consumer's own process group; owner files and `benchdb plan` hints; scratch parent refused
      inside the game, game_files, the workspace or a git tree; one
      PowerShell quoting helper (`pwsh.py`) for the four copies, with
      U+2018 to U+201B; `--on pc --import replace` refused; the replace
      copy counted and unknown free space refused; non-image and nested
      archives refused from the listing; `[data] disc_env` in place of a
      game's variable; `[disc.pc] dir` required and `*-bench`; the floor
      sent to the PC
- [x] Re-review: no CLI deletion of leftovers (benchdb only), owner files
      only classify; scratch parents resolved once; a failing `ps` is
      "cannot tell"; `mkdtemp` inside the `try`; SIGINT held during
      cleanup; the consumer's own session documented; `[data] disc_env`
      checked at load, reserved names refused; a relative `[disc] dir`
      refused, reported by `disc list`
- [ ] cat `game.toml`: `[data] disc_env` only if a script needs one, at the
      next CLI pin move (the pinned CLI rejects an unknown key)
- [ ] Untested until the share and the PC are up: a real `disc run --on pc
      --import check` and `--on local` against the mounted share
