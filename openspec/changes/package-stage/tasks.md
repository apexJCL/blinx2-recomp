## 1. CLI (branch feat/ITEM-package-stage off CLI main ba77767)

- [x] 1.1 `package/__init__.py`: `drop_stage()` after a successful wrap unless `--keep-stage`; `stage_payload` makes the stage folder only.
- [x] 1.2 `stage_hud_pack`: clone the pack (`lib.copy_file` + `_clonefile`), plain copy fallback.
- [x] 1.3 `prune_bundles`: a pruned bundle's `.package-record.json` goes with it; `--keep-bundles all` (0) prunes nothing.
- [x] 1.4 `main.py`: `--keep-stage` documented (no longer hidden); `--keep-bundles` takes `all`.
- [x] 1.5 Tests (`tests/test_incremental.py`): stage removed and the next run keeps the bundle; `--keep-stage` reuse; a failed wrap keeps the stage and prunes nothing; the prune takes the record and leaves other files; `all`; the pack cloned, failed-clone and no-clone fallbacks. The stage-reuse tests set `keep_stage`.
- [x] 1.6 `docs/commands.md`, `CHANGELOG.md`; pytest, ruff, `scripts/audit-public.sh`.
- [x] 1.7 Review fixes: windows `bundles_on_disk` takes folders only (a patch's zip, record and `.part` are not bundles); the pack is linked (`incr._linker`) and a cross-volume copy counts in the stage need; a pruned bundle's record stays when it reached no benchdb; docs say the prune runs as the wrap finishes; D2 notes the Windows read-only link warning. Tests for each, the `drop_stage` warning and `--plan` with an edited kept stage.

## 3. Follow-ups

- [ ] 3.1 A Windows double-package determinism check on the PC (review item 4), recorded by the orchestrator.

## 2. After the merge (orchestrator)

- [ ] 2.1 CLAUDE.md step 5: the `dist/` rule is now automatic for runs on a CLI past this change; keep the line as a check for older pins, or drop it.
- [ ] 2.2 Move the games' `[cli]` pins past this change at the next pin move.
- [ ] 2.3 The stages and installers already in `dist/` (report table rows 2 and 8) still need their one-off removal (benchdb or the user's `!` command); this change only stops new ones.
