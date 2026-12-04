# Tasks

Phase 1 (CLI):
- [x] `launcher.py`: the recomplauncher.json and .decompbuddy.json documents
      from game.toml, with stdlib validators and `check_text`
- [x] SPEC: `[wizard.launcher]` (`label`, `help`, `[[wizard.launcher.dumps]]`)
      and `[public.decompbuddy]`; load-time validation; the `xbr new`
      template; `docs/manifest.md`
- [x] `public export`: `.decompbuddy.json` in the tree (a tracked copy is
      refused, the pattern and `!fail` checks run, `art` must be in the
      tree); `public decompbuddy` print, `--write` and `--check`
- [x] `wizard launcher` print and `--check`; `wizard build` embeds the file
      at the top of every archive behind `launcher.WIZARD_HEADLESS`
- [x] The macOS asset becomes `-macos-arm64.zip` (wizard_build, the README
      template, docs, tests)
- [x] doctor notes (D7)
- [x] Tests: documents, validators (every rule), export entry, embedding,
      the notes, the asset names
- [x] Gates: CLI pytest, ruff check and format
- [x] Sample output for the listed games, read-only

Phase 2 (the wizard, later branch):
- [ ] `--prepare` / `--play` headless mode (D4), `RECOMPLAUNCHER=1` skips
      the update check, `wizard/check.sh`
- [ ] Settle the tar bytes and the xdvdfs check before the flip (design D4)
- [ ] `WIZARD_HEADLESS = True`; a release-candidate run under
      RecompLauncher's developer tools on Windows and macOS

Follow-ups (each game repo):
- [ ] `[[wizard.launcher.dumps]]` from Redump where a dump is listed
- [ ] `[public.decompbuddy]` description, art, links
- [ ] README edited by hand for the `-macos-arm64.zip` name when each game
      moves its CLI pin. The template changed, but `new` writes the README
      once, so existing ones keep `-macos.zip`. The lines to edit:
      cat:20, blinx:20, automodellista/recomp:18, breakdown:20, shadow:21.
