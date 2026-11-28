## Why

On 2026-11-07 the Mac reached 1.4 GB free while builds, benches, goldens,
packages and frame dumps kept landing on it a few GB at a time; nothing
stopped a command from starting on a full disk. The disk assessment
(`notes/disk-assessment/report.md` 3.4) asks for a guard rail:
every `xbr` command that writes refuses to start under a floor (80 GB on
the Mac), says where the space went and how to plan its removal through
benchdb, and can be overridden once.

## What Changes

CLI (`xboxrecomp-cli`), game-agnostic:

- **A floor per machine**, in `[disk]` of the workspace's private
  `benchdb.toml` (found as benchdb finds it): `min_free_gb` for heavy
  commands (default 20) and `light_min_free_gb` for light ones (default
  2); 0 turns either off. No workspace config (a player's machine) means
  no floor; the per-build need check (`resources.check_disk`,
  `--ignore-disk-space`) is unchanged.
- **Heavy**: `build`, `all`, `package` (not `--plan`), `extract` (not
  `--list`/`--scan`), `golden run`/`play`, and `bench build`/`all`/
  `integrate` when this machine compiles. **Light**: `frames compact`,
  `bench run`/`golden`/`pacing`/`logs`/`sync`/`buildhost`, and every bench
  build verb when `BENCH_BUILD_HOST` or `BENCH_BUILD=host` compiles
  elsewhere. Everything else is not checked.
- **The refusal** (`refused: low-disk`): the free space, the floor and its
  file, the five largest entries two levels under the workspace (sized
  with `du -sk`, os.walk where there is no du, 120 s cap), and the
  `cd <ws> && BENCHDB_CONFIG=<cfg> benchdb plan ./<entry>...` line for
  them. It deletes nothing.
- **`--low-disk-ok`**: a warning instead of the refusal, for that run.
- benchdb's config reader accepts the `[disk]` table (one key in its
  known set); nothing else in benchdb changes.

Workspace (after the merge, by the orchestrator): `[disk] min_free_gb = 80`
in `<ws>/benchdb.toml`; the orchestrator's dispatch brief prints `df -h`
(a brief change, not code).

## Impact

- `xboxrecomp-cli`: new `disk.py`, hooks in `main.py` and `bench/__init__.py`,
  `benchdb/config.py` (one key), `tests/test_disk.py`, `docs/commands.md`,
  `CHANGELOG.md`.
- Games: none until their `[cli]` pin moves; no game.toml key.
- Players: none (no workspace config).
