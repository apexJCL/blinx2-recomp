## 1. CLI (branch feat/disk-check off CLI main 445d564, tip 1f27cba)

- [x] 1.1 `disk.py`: `[disk]` from the workspace config (`benchdb.config.find`), defaults 20/2 GB, 0 off, validation; `tier(argv)` and `bench_tier(cmd, local_build, build_host)`; `check(what, path, low_ok)` raising `Refusal(code="low-disk")`.
- [x] 1.2 The refusal text: free, floor, key and file; the top five entries two levels under the workspace (`du -sk` chunks, os.walk fallback, 120 s cap); the `benchdb plan` line.
- [x] 1.3 `main.py`: the check before `build`, `all`, `package`, `extract` (argparse flag `--low-disk-ok`), and before the `golden` and `frames` tools (flag taken off argv); `refused()` shared for every path.
- [x] 1.4 `bench/__init__.py`: the check after the bench config loads, heavy only when this machine compiles (`BENCH_BUILD=local`, no `BENCH_BUILD_HOST`).
- [x] 1.5 `benchdb/config.py`: `disk` in the known top-level keys (nothing else).
- [x] 1.6 Tests (`tests/test_disk.py`, free space faked): flag parsing, tiers, bench tiers, config defaults and errors, benchdb accepts `[disk]`, find via env and walk-up, refusal text and plan line, `--low-disk-ok` once, the light floor, no config, a floor of 0, unknown free space, sizing timeout, entries and du/os.walk sizing, `build`, `package --plan`, `golden run`, `frames compact` and `bench` through `main`.
- [x] 1.7 `docs/commands.md`, `CHANGELOG.md`; pytest, ruff, `scripts/audit-public.sh`.

## 2. After the merge (orchestrator)

- [ ] 2.1 Add `[disk]\nmin_free_gb = 80` to `<ws>/benchdb.toml` (the Mac).
- [ ] 2.2 Decide the PC's floor (its own benchdb.toml under `D:\bench`, if any): keep the defaults, set a value, or 0.
- [ ] 2.3 The dispatch brief prints `df -h` before an agent starts (report 3.4; brief text, not code).
- [ ] 2.4 Move the games' `[cli]` pins past this change at the next pin move.
- [ ] 2.5 Follow-up for benchdb (or later): the same floor in benchdb's own writing verbs (`import`, `pull`), never in `plan`/`clean`.
