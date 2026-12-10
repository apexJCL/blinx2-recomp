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
- [x] `--prepare` / `--play` headless mode (D4), `RECOMPLAUNCHER=1` skips
      the update check, `wizard/check.sh` (xboxrecomp-cli
      `wizard/headless`)
- [x] Settle the tar bytes (design D4: the builder makes every Linux byte;
      the manifest ships in the macOS and Windows archives only)
- [ ] The xdvdfs check (design D4) under RecompLauncher's developer tools:
      waits on the user's go to download them and a Redump ISO
- [x] Review fixes: the build tree under `{data}/cache/work`,
      the Windows path-length check, `--play` execs on macOS and waits in a
      kill-on-close job on Windows (128+signal otherwise), the stamp
      removed only after `import --check` passes, build-path tests on a
      stand-in CLI
- [ ] A release-candidate run under RecompLauncher's developer tools on
      Windows and macOS
- [ ] `WIZARD_HEADLESS = True`, its own step after the xdvdfs check and
      the release-candidate run (kept `False`; the archive
      tests cover both values)
- [ ] `import --check` gives a machine-readable verdict (an exit code or
      `--json`) so `cliRefusal` stops reading dump.py's wording (design
      D4); the wizard keeps the text reading for older CLI pins

Follow-ups (each game repo):
- [ ] `[[wizard.launcher.dumps]]` from Redump where a dump is listed
- [ ] `[public.decompbuddy]` description, art, links
- [ ] README edited by hand for the `-macos-arm64.zip` name when each game
      moves its CLI pin. The template changed, but `new` writes the README
      once, so existing ones keep `-macos.zip`. The lines to edit:
      cat:20, blinx:20, automodellista/recomp:18, breakdown:20, shadow:21.
