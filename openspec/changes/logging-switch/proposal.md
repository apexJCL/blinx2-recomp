# Logging: one switch, quiet for players, filterable and thorough on demand

Spike the tracker item (the user, 2026-11-12): "all games have logging disabled
globally through a flag, enabled by default, so that end-users don't end up
with massive logs. [...] split it in an appropriate manner, so it's
filterable, limited and thorough when needed."

## Why

- Logging today has no single owner. The toolkit has about 1,400 raw
  `fprintf(stderr, ...)` calls, 158 `xbox_log()` calls (its own file,
  `xbox_kernel.log`, flushed every line), around 80 `RECOMP_TRACE` keys, and
  mod lines (`[MOD <name>]`) that nothing gates. Each of the nine game repos
  has its own copy of the stdio redirect and the crash printer. Nobody can
  say "log less" in one place.
- The biggest files are not the game's own logs (measured in design.md §2):
  - **Proton's log.** The bench sets `PROTON_LOG=1`, and Proton then sets
    `WINEDEBUG=+seh,+unwind,...` because nothing set it first. Every
    exception the runtime takes on purpose (VEH MMIO traps, guest faults it
    handles) writes several `trace:seh` lines. That comes to 44-190 MB a
    minute on JSRF, BLiNX 1, SSX 3 and Auto Modellista, and 772 MB in
    6 minutes on Burnout 3.
  - **The flip trace** (`RECOMP_TRACE=flip`), which harnesses turn on:
    2-4 MB a minute.
- A player's default log is small but never ends. Untraced runs write
  130-330 KB in the first minute, mostly boot lines, and then a steady
  trickle of 4-9 KB a minute (`[NV2A]
  vblank` every 10 s, `[d3d11] present #N` every 300 flips, every 512th
  `[HEAP]` allocation). The launchers keep 10 sessions. A trace key left in
  `launch.env`, or `PROTON_LOG=1`, writes gigabytes, and only SteamOS caps
  that (`LOG_MAX_MB`).
- Every line costs the walker, and under Wine it costs more (
  the tracker item). A line that nobody reads should cost one load and one branch.

## What changes

- **Toolkit logger (`recomp_log`)**: thirteen fixed categories (`core`,
  `kernel`, `file`, `gpu`, `backend`, `present`, `audio`, `input`,
  `enhance`, `menu`, `mod`, `game`, `prof`; design.md §4), each crossed with
  five levels (error, warn, info, debug, trace). Lines are gated by a header-inline test of a byte table before
  any argument is evaluated. One sink writes them: the stdio log file,
  through the buffer.
- **One switch, one filter syntax**: `RECOMP_LOG=<level>` or
  `RECOMP_LOG=<level>,gpu:debug,kernel:warn,...` (config tier), mirrored
  by `log.filter` in `config.toml`. The presets are `off`, `quiet` (the
  default), `info`, `verbose` and `thorough`.
- **A Logging section in the in-game menu** (Debug page), so players can
  change it there: a preset row, plus one level row per category. It
  applies live and is saved like the other settings.
- **The player default is `quiet`, not nothing** (the user's choice,
  2026-11-12): errors, warnings and a
  short boot banner (build, toolkit sha, backend, scale), then the crash and
  `[FATAL]` reports. That is a few KB a session.
  - `off` drops even the warnings. Crash reports are written at every
    setting. A Windows exe started without the launcher writes them to
    `crash-<stamp>.txt`, where today they go nowhere.
  - Nothing is lost for a bug report: a 256-line in-memory ring of recent
    `info` lines goes into the crash report. To fill it under `quiet`,
    `info` lines pass the gate and are formatted into the ring only, at
    0.6 µs each under Proton, about 0.6 ms a minute.
- **Explicit requests win**: a `RECOMP_TRACE` key or a `RECOMP_DEBUG` dump
  prints its lines at any level, since someone asked for them. A harness
  needs only `RECOMP_LOG=info` for the default lines it parses (`[ENHANCE]`,
  `PAD:`, `[PADREC]`, `[MEM] exit`, `[NV2A] vblank`, `[d3d11] present #N`,
  `[DUMP] budget`).
- **Limits**: a per-call-site budget and rate limit (`RLOG_EVERY`,
  `RLOG_BUDGET`) and repeat folding ("last line repeated N times"). The file
  has a size cap per session (`log.max_mb`, default 32 MB), after which only
  errors and crash reports are written. The launchers keep 5 sessions
  (10 today) and trim old ones to 64 MB on every OS, with
  `xbox_kernel.log` rotated alongside. The launcher's key becomes
  `LOG_KEEP_MB` (was `LOG_MAX_MB`), so it reads apart from the game's
  `RECOMP_LOG_MAX_MB` in the same launch.env. The toolkit prunes its own
  `crash-<stamp>.txt` files to 5.
- **`xbox_kernel.log` is kept, behind a gate**: off for players, whose
  kernel lines go to the one log as the `kernel` category, and on with
  `log.kernel_file=1`, which the harness sets with no end date, so
  `run_game.sh` and benchdb keep their artefact.
- **Proton and Wine logs**: the bench sets `WINEDEBUG` itself when
  `PROTON_LOG=1` (no `+seh`, no `+unwind`), so Proton's default does not
  apply. The Proton log stays on in the bench, without the exception
  tracing; `BENCH_PROTON_SEH=1` is the opt-in for the old behaviour, and
  `BENCH_PROTON_LOG` stays the size mode (cap, full, off). The
  player launchers never set `PROTON_LOG`.

## Impact

- Toolkit: new `src/platform/recomp_log.{c,h}`, the env rows, then the call
  sites converted by subsystem (mechanically: `fprintf(stderr, "[TAG]` maps
  to a category). `xbox_log()` becomes a shim over `recomp_log`.
- Games: the nine `main.c` copies take a toolkit `recomp_log_host_setup()`
  (stdio redirect, buffer and crash sink) in place of their own
  `host_stdio_setup` (ties to the tracker item). The crash printers write through
  the crash sink, which is never filtered.
- CLI: golden, golden_run, bench, pacing, hudmap, audio_check, report.py's
  replay check and bench_matrix set `RECOMP_LOG=info` and
  `RECOMP_LOG_MAX_MB=0` (old toolkits ignore the variables, so this lands
  first). Bench sets
  `WINEDEBUG`. Packaging: `launch.env.default` gains a commented
  `RECOMP_LOG=` line, the launchers cap the log size on every OS, and the
  bug-report template asks for `RECOMP_LOG=thorough` in place of
  `xbox_kernel.log`.
- Mod API: a `log_level()` entry, so `XBOX_MOD_API_VERSION` goes from 10
  to 11.
- Goldens: no frame changes. The harness turns on what it parses, and goldens
  otherwise run at stock.
- An exception to the rule "Opt-in features default OFF and never change
  stock behaviour", asked for by the user: the stock *log* gets quieter.
  What the game does is unchanged.
