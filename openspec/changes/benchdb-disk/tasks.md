## 1. Spec

- [x] 1.1 Proposal, design and tasks (this change).

## 2. CLI (worktree off `xboxrecomp-cli` `main`, branch `feat/benchdb-disk`)

- [x] 2.1 Backlog items do not pin (D1); test.
- [x] 2.2 Refs from the main checkouts plus a worktree's own specs (D2); test.
- [x] 2.3 An empty `wt/<name>` is not live (D3); test.
- [x] 2.4 `--release-failsafe` and `[clean] orchestrator`, logged in the plan (D4); tests, config check.
- [x] 2.5 Build trees in a worktree (D5); test.
- [x] 2.6 Scratchpad items (D6); test.
- [x] 2.7 The `outputs` root kind (D7); tests.
- [x] 2.8 Neutral host names in benchdb (D8).
- [x] 2.9 `docs/commands.md` and `CHANGELOG.md`.
- [x] 2.11 Review fixes: TASKS/RESUME Backlog pins (D1), named fail-safe
  release limited to no item or only closed, `BENCHDB_AGENT` required (D4),
  live worktree and `wt/build-matrix` build trees kept (D5), a worktree's
  changed and untracked files and `../notes` read (D2); tests.
- [x] 2.12 Second review: `wt/build-matrix` itself and by realpath (D5),
  notes-only `wt/<name>` live until copied (D3), no-merge-base and
  ignored files read, fail-closed tests for `own_files` (D2).
- [x] 2.10 Gates: `uv run pytest tests`, `uv run ruff check . && uv run ruff format --check .`, `scripts/audit-public.sh`.

## 3. After the merge

- [ ] 3.1 Add `orchestrator = "<slug>"` under `[clean]` in the workspace `benchdb.toml`.
- [ ] 3.2 Add outputs roots for the main checkouts' build and stage dirs, if wanted.
- [ ] 3.3 Plan `wt/` build trees and scratchpad items, then clean, one plan per batch.
