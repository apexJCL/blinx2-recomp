# CRI ADX detection in `xbr new` and `analyze`

## Why

CRI's ADX manager keeps its threads apart by priority and `SuspendThread`
alone. Its lock raises the holder to time critical and suspends the helper
threads; on the console's one CPU that stops them. On several host cores
they keep running, the handshake races, and the port hangs at boot, in a
menu or at a load, or starves its audio. The tracker item measured the guest lock x
`guest_sched` x guest CPUs matrix on seven titles (four with ADX) and found
`RECOMP_GUEST_LOCK=1 RECOMP_DEBUG=guest_sched=1` the combination to try
first on an unknown ADX title, and the lock alone a bad first try (it hung
at boot on two of four). A porter today has to know this. The CLI can see
ADX in the XBE and say it.

## What changes

- **Detection (CLI, game-agnostic).** An XBE links ADX when any section
  holds an `adxm_` string (the manager's error strings,
  `adxm_goto_mwidle_border`, `adxm_destroy_thrd`) or has a Sofdec section
  (`PSGSFD*`; BLiNX 2 names them `PSFD*`). No game constant: the patterns
  are CRI's.
- **`xbr new`** on an ADX title writes `src/env/recomp_env_game.h` with
  `D(GUEST_LOCK, "1")` and `D(GUEST_SCHED, "1")` in
  `RECOMP_ENV_GAME_DEFAULTS`, each with a comment saying why, the CMake
  lines that add it to the toolkit's `recomp_env` target, `docs/env.md`
  and `game.env_header`. A title without ADX gets none of it. When the
  toolkit's table lacks a row, `new` notes it.
- **`analyze`** (its `parse` stage) writes `middleware.json` to
  `pipeline.out` and, on an ADX title whose `env_header` has neither row,
  prints the tracker item's notice (a game with either has made its choice). It never edits a game's defaults.
- **`[pipeline] adx_notice`** (default true): a game that measured and
  settled on another choice turns the notice off; `analyze` then prints
  the one-line finding.
- Out of scope: any toolkit default.
