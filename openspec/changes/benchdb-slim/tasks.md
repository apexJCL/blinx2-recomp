## 1. Spec

- [x] 1.1 Proposal, design and tasks (this change).

## 2. CLI (worktree off `xboxrecomp-cli` `main` ba77767, branch `feat/ITEM-benchdb-slim`)

- [x] 2.1 `plan --slim` and `[clean.slim]` (D1); tests: bulk planned, keep
  list stays, small skipped, golden, sub-path citation, live topic, never
  path, run being written, link, young, orchestrator and tracker required.
- [x] 2.2 `plan --pressure` (D2); tests: 1-day ages, Backlog keeper and
  releasable fail safe released, golden, open, unknown and live kept,
  budget trimming oldest first, replace covered items, orchestrator only.
- [x] 2.3 `budget_gb` and `budget_exclude` (D3); config tests; `BUDGET:` line.
- [x] 2.4 `benchdb status` (D4); test.
- [x] 2.5 `clean` re-plans with slim and pressure; listing rows (D5); tests.
- [x] 2.6 `docs/commands.md` and `CHANGELOG.md`.
- [x] 2.7 Gates: `uv run pytest tests`, `uv run ruff check . && uv run ruff format --check .`, `scripts/audit-public.sh`.
- [x] 2.8 Review fixes: a dump dir with a live citation inside stays; pressure
  takes rows only in budgeted local roots and releases Backlog and fail-safe
  pins only by name; started-work pins hold under slim; topic-relative golden
  spellings; a failing run's day under pressure; live topics under pressure;
  the clean hint names the orchestrator (D1, D2, D6); tests.

## 3. After the merge

- [ ] 3.1 Add the budgets to the workspace `benchdb.toml`: `runs` 40,
  `wt` 40 with `budget_exclude = ["build-matrix"]`, `scratch` 10.
- [ ] 3.2 `benchdb status`, then `plan --slim runs` as the orchestrator,
  read it, and clean it.
