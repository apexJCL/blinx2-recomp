# Tasks

- [x] CLI: `wt.py` (find, plan, refuse, apply), `wt new` and `wt repos`
      before the manifest load in `main.py`, `[wt]` known to benchdb's
      config loader
- [x] Tests on temp git repos: absolute paths from any cwd, links (absolute
      targets, globs, partly tracked dirs), clones (tracked files win,
      symlinks kept, copy fallback), base order, branch reuse, every
      refusal, `--add`, `--dry-run` writes nothing, the disk floor
- [x] Docs: `docs/commands.md` (`xbr wt new`), CHANGELOG, top-level help
- [x] Gates: CLI pytest, ruff check and format, `audit-public.sh`, noreply
      identity
- [x] One `--dry-run` against the real workspace; output on the item

Review fixes (review of CLI 9389d90):
- [x] Every branch (from NAME, `--branch`, `REPO=`) passes `git
      check-ref-format --branch` for every repo before any write
      (`bad-name`)
- [x] A bare `--base` that differs from a configured base refuses
      (`base-conflict`); `REPO=BRANCH` overrides and the plan line says
      `overriding <source> <base>` (D3)
- [x] An explicit `--base` for an existing branch refuses (`base-unused`)
- [x] A failure part way `rmdir`s the folders the run made that are still
      empty and names the rest (D6)
- [x] A worktree whose real path is inside a main checkout refuses
      (`wt-in-repo`); `[wt.repos]` keys, `path` and rules are relative
      with no `..`; a cloned symlink entry links to its real path; a rule
      inside another's whole link or clone is skipped with a warning (D4)
- [x] Docs: "no default rule names `build*/`"; one clonefile per entry
- [x] Tests: partial failure (second repo fails: first kept, remove line
      printed, no empty dir; first repo fails: no `wt/`), bad branch
      names, a bare `--base` across repos, `--base` on an existing
      branch, `--add` to a populated set, symlinks inside and as a clone
      entry, a `.venv*` glob with two matches, a nested rule, a set inside
      a main checkout (config and symlink), `[wt.repos]` paths
- [x] Gates again: CLI pytest, ruff, `audit-public.sh`, noreply identity,
      real `--dry-run` runs (one with `xboxrecomp --base main`)

Notes from the implementation:
- A link git does not ignore is warned about after the add: a rule with
  a trailing slash (`game_files/`) matches the main checkout's folder but
  not the worktree's link, and `git add -A` would commit it. cat's and
  blinx's rules (`/game_files`, `/.venv*`, `/third_party`, `bench-logs`)
  match links.
- b3's game.toml makes `pipeline.out = "build/xr"` a clone: the rule comes
  from the game: no default rule names `build*/`, but a game's may (D4).
