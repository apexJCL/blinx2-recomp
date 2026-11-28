# Design: logging-switch

Spike findings first (§1-§3), then the proposed design (§4-§9), the
decisions (§10) and the user's answers (§11). Measured at toolkit 3edd6551,
cat 76111da0 and CLI main f6727a60.

## 1. Inventory

### 1.1 Where lines come from

| Source | Count | Gate today | Where it lands |
|---|---|---|---|
| Toolkit raw `fprintf(stderr, ...)` | 1,408 sites: kernel 638, d3d 227, enhance 225, apu 97, usb 84, video 65, nv2a 31, input 20, platform 19 | One of: always; a call-site budget (63 budgeted sites); a `RECOMP_TRACE` key; a `RECOMP_DEBUG` key | stderr |
| `xbox_log()` (kernel) | 158 sites, 13 subsystem tags (FILE, MEM, THREAD, ...) | `RECOMP_LOG_LEVEL` 0-4, default 2 (info). The test runs inside the call, after argument evaluation. `fflush` after every line | `xbox_kernel.log` in the cwd, truncated every launch; stderr if the open fails |
| `RECOMP_TRACE` keys | ~80 rows (`flip`, `pacing`, `apu`, `tex`, `vsh`, `hud`, ...) | Off unless set | stderr |
| `RECOMP_DEBUG` dumps | `fb_dump`, `d3d11_dump`, `pb_mlog`, ... | Off unless set | stderr, plus their own files |
| Mods | `api_log` (`[MOD <name>]`, enhance/mod.c:207): cat 85 calls, blinx 15, jsrf 5 | Never | stderr |
| Menu and overlay | `[OVERLAY]`, `[TOAST]`, `[MENU]` lines | Always, on events | stderr |
| Game side (9 repos) | 10-16 `printf` and 17-90 `fprintf(stderr)` each, outside generated code | Mostly always (boot, fixes) | stdout or stderr |
| Crash reports | Each game's `crash_printf` (b3: `fault_printf`, `[FAULT]`), and the toolkit's `[FATAL]` (recomp_fatal.c) | Always | stderr. The games' `crash_printf` formats with `vsnprintf`, then uses `write(2)` on POSIX and `vfprintf` plus `fflush` on Windows (cat main.c:200-221). The toolkit's `[FATAL]` uses `write(2)` on POSIX and `WriteFile` on Windows (recomp_fatal.c:150-191) |
| Stdio redirect | `RECOMP_STDIO_LOG=<file>`; nine copies of `host_stdio_setup` in the games' main.c | Set by every launcher and every harness | One file per session |
| Proton and Wine | `steam-default.log` (`PROTON_LOG=1`); `umu.log` (the SteamOS launcher, last launch only) | The bench sets `PROTON_LOG=1` by default (`BENCH_PROTON_LOG=cap`). Players only when they set it in launch.env | The run dir, or `logs/` |

Where stderr and stdout go:
- **Windows GUI exe with no RECOMP_STDIO_LOG** (a double-clicked exe):
  nowhere. Every line is still formatted and the CRT call is still paid (§3).
- **macOS .app** started from Finder: `/dev/null`, unless the launcher
  script redirects it, which it does.
- **Launchers** (Windows `launcher.c`, SteamOS `launch.sh`, the macOS game
  launchers): `logs/game-<stamp>.log`, keep 10 (`LOG_KEEP`).
  `xbox_kernel.log` is written into `logs/` (the cwd) and rewritten every
  launch.
  - Only `launch.sh` caps old sessions' size (`LOG_MAX_MB` 64: first and
    last halves).
  - None of the shipped `launch.env.default` files sets a trace or log key.

### 1.2 Lines printed by default, with no trace key

Bounded (a budget, once, or first N):
- `[KERNEL]` (63 budgeted sites, 3-20 lines each)
- `[CS] waiting on guest lock` (16)
- `[FILE]`/`[PATH]` (one per distinct missing file, `missing` key, on by
  default)
- `[OHCI0]` events
- `[GPU] flip N: read=` for the first 4 flips
- the `[ENHANCE]` boot block
- `[d3d11] surface/zeta` once each

Unbounded, for as long as the game runs:

| Line | Rate | Site |
|---|---|---|
| `  [NV2A] vblank N: last 600 in ... gap ...` | every 600 vblanks (10 s) | kernel_bridge.c:3714 |
| `[d3d11] present #N`, `shaders:`, `blend:`, `2D blits` | flip 1, then every 300 flips | nv2a_pb_d3d11.c:7153-7183 |
| `[metal] present #N`, 2D blits | flip 1, then every 300 flips | nv2a_pb_metal.m:4881, 4909 |
| `textures.pack: N hits so far` | every 600 flips with a pack | d3d11.c:5424, metal.m:4513 |
| `  [HEAP] #N alloc` / `free` | first 32 (8), then every 512th | xbox_memory_layout.c:6448, 6499 |
| HAL irq-wait warning | every second while an IRQ stalls | kernel_hal.c:667 |
| `[INPUT] t=... buttons=` | every input-script step (scripted runs only) | |

### 1.3 What the harness parses

All in xboxrecomp-cli. The lines marked **default** print with no trace
key, so a quiet default would break them unless the harness asks for them
(§7).

| Line | Parser | Printed by |
|---|---|---|
| `[D3D11\|METAL\|GPU] flip N ... batches B` | golden_run.py:126, golden.py:971 | trace `flip` |
| `[GPU] flip N T ms`, `[PACING] ...` | golden.py:998, pacing_stats.py | trace `flip`, `pacing` |
| `[D3D11] flip ... present 0x.. walker 0x..` | bench/checks.py:41 | trace `flip` |
| `[d3d11] present #N:` (flip-count fallback) | run_game.sh:319, run_game.ps1:273 | **default** |
| `[CRASH]` / `[FAULT]`, the native-stack line | checks.py:86, golden_run.py:518, report.py:940, symbolize.sh | **default** (crash path) |
| `[FATAL]` | report, checks | **default** (crash path) |
| `[ENHANCE] render.scale= display.aspect= present.pacing= textures.pack= key=` | golden.py:1135-1245, benchdb ingest | **default** |
| `PAD: script of N step`, `[PADREC] play ... ended` | golden.py:2353, report.py:922 | **default** with a pad script |
| `[MEM] exit k=v` | benchdb/parse.py:540, checks | **default** at exit |
| `  [NV2A] vblank N: ...` | pacing_stats.py:65 | **default** |
| `[DUMP] budget:` | frames.py:119 | with `fb_dump`/`d3d11_dump` (a debug key) |
| `[hud.*]`, `[TEXPACK] miss`, `[APU]`, `[AUDIO-HOST]` | hudmap, enhance/imported.py, audio_check.py | trace keys, or a pack |
| `xbox_kernel.log` (artefact) | run_game.sh:457 copies it; benchdb ingest kind `kernel-log` | **default** |

## 2. Volume

### 2.1 Store survey (bench-logs, 2,489 runs, 2026-10 to 2026-11-12)

Medians per game. "Proton" counts the bytes the cap cut as well, that is,
what was written to disk.

| Game (exe) | Runs | game-stdio MB/min (median / max) | xbox_kernel.log KB/min | Proton log MB/min (median / max) | Usual trace keys |
|---|---|---|---|---|---|
| BLiNX 2 (`cat_recomp`) | 2,031 | 0.09 / 4.24 | 10.5 | 1.1 / 45.6 | `flip` |
| BLiNX 1 | 57 | 0.27 / 2.30 | 6.4 | **119 / 122** | `flip` |
| JSRF (`skates`) | 312 | 2.20 / 2.47 | 6.7 | **127 / 141** | `flip` |
| SSX 3 | 52 | 1.96 / 2.18 | 19.7 | 44 / **162** | `flip` |
| Auto Modellista | 24 | 0.11 / 2.36 | 6.9 | **174 / 189** | none |
| QRS | 6 | 1.28 / 1.68 | 11.1 | 53 | `flip` |
| Burnout 3 | (Deck) | 3.4 MB in 6 min | | **772 MB in 6 min = 129** | `flip` |

What fills the logs:
- **The game log with `flip` on** is the three per-flip lines: `[D3D11]`
  42%, `[GPU]` 28% and `[PB-PERF]` 24% of an SSX 3 golden log (1.57 MB in
  48 s). Everything else is 6%.
- **The game log without trace keys** is 140-280 KB a run. That is mostly
  the boot: `[FILE]` 40-48%, `[KERNEL]` 8-17%, `[d3d11]` 9-22%, plus
  `[PATH]`, `[CS]`, `[HEAP]` and `[CONTIG]`. JSRF adds 1,300 `[BRIDGE]`
  lines (47%).
- **The Proton log** in a capped SSX 3 golden (32.9 MB written in 48 s):
  139,132 `trace:seh` lines and 11,598 `warn:seh`, 2,801 `trace:unwind`,
  and fewer than 1,200 of anything else.

### 2.2 the Linux/Proton host runs (GE-Proton11-7, D3D11, headless gamescope)

Six runs on 2026-11-12, one at a time under the run lock. Each run had its
own run dir, and sizes were sampled every 10 s.
- BLiNX 2 used exe d6de29d0a893 (cat main, with the tracker item's buffering).
  JSRF used f0c57046ab55 (2026-10-26, before the tracker item, so `_IONBF`).
- "Player" means only what a launcher sets (`RECOMP_STDIO_LOG`). BLiNX 2
  ran its stage-1 input script; JSRF sat at attract.

| Run | Length | game-stdio | of which, first 60 s | after 60 s | xbox_kernel.log | Proton log |
|---|---|---|---|---|---|---|
| BLiNX 2 player | 300 s | 147 KB | 130 KB | **4.3 KB/min** | 17 KB | — |
| BLiNX 2 harness (`flip,pacing=all`) | 105 s | 2.38 MB | | **1.1 MB/min** | 17 KB | — |
| BLiNX 2, `PROTON_LOG=1` | 90 s | 132 KB | | 4.2 KB/min | 17 KB | 1.5 MB (1.0 MB/min): 6,734 `trace:seh`, 7,678 `trace:unwind` |
| JSRF player | 300 s | 367 KB | 332 KB | **8.8 KB/min** | 55 KB | — |
| JSRF, `PROTON_LOG=1` | 90 s | 342 KB | | | 56 KB | **163 MB (109 MB/min)**: 1,442,443 `trace:seh`, 120,213 `warn:seh` |
| JSRF, `PROTON_LOG=1` + our `WINEDEBUG` (D7) | 90 s | 335 KB | | | 58 KB | **107 KB** (1,262 lines, 331 `loaddll`) |

What the runs show:
- **A player log is mostly the boot.** 130-330 KB comes in the first minute:
  - BLiNX 2: `[FILE]` 44%, `[KERNEL]` 16%, `[d3d11]` 14%, `[CS]` 5%.
  - JSRF: `[PATH]` 34%, `[FILE]` 27%, `[BRIDGE]` 17%.
- **After that a trickle of 4-9 KB a minute:** `[NV2A] vblank`, `[d3d11]
  present/shaders/blend` every 300 flips, `[INPUT]` with a script, and
  `[HEAP]`. That is about 0.5 MB in a 1-hour session, times 10 kept
  sessions. Small, but it never stops, and every line is paid for (§3).
- **The harness trace is 250 times the player's steady rate.** It is
  `[D3D11]` 40%, `[GPU]` 25%, `[PB-PERF]` 22% and `[PACING]` 7%: four lines
  a flip.
- **Our own `WINEDEBUG` takes the Proton log from 163 MB to 107 KB** on
  JSRF in 90 s, a factor of 1,600. The `loaddll` lines symbolize.sh needs
  are all still there (331 against 330).

### 2.3 Where `+seh` comes from

Nothing we ship sets `WINEDEBUG`. Proton sets it:
`self.env.setdefault("WINEDEBUG", "+timestamp,+pid,+tid,+seh,+unwind,+threadname,+debugstr,+loaddll,+mscoree")`
runs when `PROTON_LOG` is set (GE-Proton11-7 `proton`, line 2235), and only
when `WINEDEBUG` is unset (`setdefault`).
- **The bench** sets `PROTON_LOG=1` on every run unless
  `BENCH_PROTON_LOG=off` (run_game.sh:87-91). It keeps 8 MB from each end
  after the run (`cap_log`), but the whole file is written first: 772 MB on
  a Deck whose disk is 91% full.
- **The SteamOS launcher** sets `PROTON_LOG_DIR` only when a player sets
  `PROTON_LOG=1` in launch.env, and trims old sessions to `LOG_MAX_MB`.
  The live session is not trimmed.
- **`+seh` volume follows the runtime's own exceptions.** BLiNX 2 takes few
  (1 MB/min); JSRF, BLiNX 1, Auto Modellista and Burnout 3 trap often.

The bench uses the Proton log only for the `+loaddll` lines (symbolize.sh's
fallback for the exe's load address) and for Wine's own `err:`/`fixme:`.
Neither needs `+seh` or `+unwind`.

## 3. Cost of a line

`logcost` probe (throwaway, scratchpad): 100-byte lines like `[GPU] flip`.
- Mac: M-series, native arm64, stderr to `/dev/null`.
- Proton: the Linux/Proton host, GE-Proton11-7, built as a GUI-subsystem exe with llvm-mingw
  (so stderr has no descriptor, as when a player double-clicks the exe).

| Case (ns per call) | Mac | Proton |
|---|---|---|
| empty loop (baseline) | 0.4 | 2.1 |
| `xbox_log` filtered out (the call, then its test) | 1.0 | 2.2 |
| inline byte-table test, filtered out (§5) | 0.3 | 0.3 |
| `fprintf(stderr)` as launched (Mac: `/dev/null`; Proton: no descriptor) | 969 | 1,048 |
| `fprintf` to a file, unbuffered (`_IONBF`, what 8 games use today) | 1,609 | **113,443** |
| `fprintf` to a file, 64 KB buffer | 260 | 974 |
| `xbox_log` written (`fflush` a line) | 1,761 | 2,028 |
| `xbox_log` written, buffered | 336 | 2,006 |
| `snprintf` to memory (the ring) | 223 | 620 |

(The Proton loop's baseline is 2.1 ns because the counter is volatile; the
inline test was hoisted.)

What follows from these numbers:
- **A filtered-out line already costs nothing measurable**, whether it is
  `xbox_log`'s test inside the call or an inline mask test before the
  arguments: 0.3-1 ns, under the loop's own noise. The proposed gate
  (§5) keeps that, and also skips evaluating the arguments.
- **A written line is what costs.** It costs 1-2 µs natively when
  unbuffered, and **113 µs under Wine**, where each unbuffered write is a
  server round trip. On a game without the buffer, the four flip-trace
  lines then cost about 0.45 ms a frame.
  Buffering cuts it to 1 µs, a factor of 116. Only BLiNX 2 has
  it today, which is why the tracker item matters. `xbox_log` stays at 2 µs under
  Wine even when buffered: its `GetLocalTime` and critical section cost more
  than the write.
- **A line to stderr that goes nowhere still costs full price.** The
  formatting happens either way, and on Windows the CRT call happens too. So
  "no log file" alone saves disk but not CPU. Only the gate before the
  format saves both.
- **The in-memory ring** costs one `snprintf` (0.2 µs on the Mac, 0.6 µs under Proton). That is
  fine for info lines at their measured rate (about 1,000 a minute), and
  too much for the per-flip trace lines, which therefore do not enter it.
  The ring holds `info` and lower even under `quiet`, so the gate passes
  every `info` line (§5): under `quiet` each one pays that `snprintf` and
  goes only to the ring. At about 1,000 a minute, that is 0.6 ms a minute
  under Proton, or about 10 µs a second. `debug` and `trace` lines are
  still stopped at the gate. With `log.ring=0`, quiet stops `info` at the
  gate as well.

## 4. The split: categories

A line gets one category. The current tags map onto them mechanically, so
the conversion needs no judgement per line. The tag text stays the same,
so the parsers and people's grep habits keep working.

| Category | Tags today (examples) | Default level |
|---|---|---|
| `core` | `[BOOT]`, `[ENV]`, `[EXIT]`, `[THREAD]` roles, `[WATCHDOG]` | warn |
| `kernel` | xbox_log subsystems, `[KERNEL]`, `[BRIDGE]`, `[CS]`, `[HEAP]`, `[CONTIG]`, `[IRQ]`, `[SUSPEND]` | warn |
| `file` | `[FILE]`, `[PATH]`, `[READ]`/`[WRITE]`, missing-file report | warn |
| `gpu` | `[GPU]`, `[PB*]`, `[NV2A]`, `[PGRAPH*]`, `[VSH*]`, `[SHADER]`, `[TEX*]` | warn |
| `backend` | `[d3d11]`, `[D3D11*]`, `[metal]`, `[METAL]`, `[CPU-PX]` | warn |
| `present` | `[PRESENT]`, `[SDL3]`, `[PACING]`, the flip hold | warn |
| `audio` | `[APU*]`, `[DSP]`, `[XA2]`, `[AUDIO-*]` | warn |
| `input` | `[INPUT]`, `[OHCI*]`, `[KEY]`, `[MOUSE]`, `PAD:`, `[PADREC]` | warn |
| `enhance` | `[ENHANCE]`, `[TEXPACK]`, `[ACTION]`, `[OVERLAY]`, `[TOAST]` | warn |
| `menu` | the menu's input and settings | warn |
| `mod` | `[MOD]`, `[MOD <name>]` | warn |
| `game` | game-repo lines (main.c, fixes, the game's own reports) | warn |
| `prof` | `[MEM]`, `[PROF]`, `[DPCPROF]`, `[PB-COST]` | warn |

There are thirteen categories, so the table fits in 16 bytes, one cache
line with room to spare.

Mods keep `api_log`, which becomes category `mod` at `info`. They also
get a new `log_level(level, fmt, ...)` entry at the end of the mod API
table, in a new "version 11" block. A new entry means a version bump:
`XBOX_MOD_API_VERSION` is `10u` today (mod.h:59) and becomes `11u`. A mod
built against 10 still loads and keeps `api_log`, and a mod that calls
`log_level` checks the table's size first, as the header asks for every
block after version 1.

## 5. Levels and the gate

The levels are `error` < `warn` < `info` < `debug` < `trace`, plus
`off`, which is below them all.

| Level | Meaning | Examples |
|---|---|---|
| error | something broke; the run may be wrong | a device lost, a shader that failed to compile, an unimplemented ordinal called |
| warn | odd but survivable, once or rare | a missing file, a refused setting, a stall over 1 s |
| info | the run's shape: the boot banner and setting echo, state changes, the periodic summaries | `[ENHANCE]` block, `[NV2A] vblank`, `present #N`, `PAD: script`, `[MEM] exit` |
| debug | detail useful to a developer, bounded | the budgeted `[KERNEL]`, `[HEAP]` and `[CS]` lines, `[FILE]` opens |
| trace | per-call or per-flip detail | what the `RECOMP_TRACE` keys print |

The header gate:

```c
/* max(file level, ring level) per category */
extern uint8_t recomp_log_max[RLOG_NCAT];
#define RLOG(cat, lvl, ...) \
    do { if (__builtin_expect(recomp_log_max[cat] >= (lvl), 0)) \
             recomp_log_emit((cat), (lvl), __VA_ARGS__); } while (0)
```

- A filtered line is one byte load and a not-taken branch. Its arguments
  are never evaluated (0.3 ns measured, §3).
- The gate tests the higher of two levels: the category's file level
  (from the filter) and the ring's level (`info` while `log.ring` > 0,
  else `off`). Otherwise the ring would never fill under `quiet`.
  `recomp_log_emit` then checks the file level itself: a line above it
  goes only to the ring. So under `quiet` an `info` line costs a format
  (§3) but no write.
- `RLOG_FORCE(cat, ...)` is for lines someone asked for: a `RECOMP_TRACE`
  key's output and the `RECOMP_DEBUG` dumps' own lines. The key is the
  request, so these print at any level except `off`. That keeps every
  harness that sets `RECOMP_TRACE=flip` working with no other change.
- `RLOG_EVERY(cat, lvl, n, ...)` prints the first line, then one in n
  (it replaces the hand-written `% 512` and `% 600`).
  `RLOG_BUDGET(cat, lvl, n, ...)` prints n lines, then one "budget spent"
  line (it replaces the 63 static counters and `kernel_budget`). Both keep
  a static per-site counter, the way the code does by hand today.
- **The sink.** `recomp_log_emit` formats into a 512-byte stack buffer,
  then:
  - folds a line equal to the previous line of the same site
    ("last line repeated N times", flushed on the next different line or
    at the flip);
  - writes it to the stdio log stream, which recomp_stdio buffers and
    flushes once a flip;
  - copies `info` and lower into the ring (§8).
- **Threads.** Guest threads, the present thread and the audio thread all
  log, so every piece of state the sink shares is either locked or atomic:
  - Repeat folding keeps the last line's site, hash and count under the
    sink's one mutex, which is held only for the compare, the count and
    the write to the stream. The format happens before the lock, into the
    caller's stack buffer. Two threads that alternate lines at one site
    simply fold less.
  - The cap's byte counter is a 64-bit atomic `fetch_add` of the line's
    length. The thread that crosses `log.max_mb` swaps a `capped` flag
    from 0 to 1 and writes the one "log cap reached" line; the others
    see the flag and drop below `error`.
  - The ring's slot index is an atomic counter. Each thread writes only
    the slot it reserved, with no lock, so a reader during a crash may see
    one torn line (§8).
  - The level table is bytes, written whole by the menu or config thread
    and read with no lock: a line logged during a change sees the old or
    the new level, both of them valid.

  There is no timestamp by default. The harness lines carry their own
  flip or ms, and a timestamp costs a clock read per line.
  `log.timestamps=1` (`RECOMP_LOG_TIMESTAMPS=1`, §6) adds the ms since boot
  to the session log's lines, read from the monotonic clock. `xbox_log`'s line format (`[hh:mm:ss.mmm] INFO [FILE ]`) is
  kept only in `xbox_kernel.log` while that file exists (§9).

## 6. One place to configure it

| Key | Tier | Values | Default |
|---|---|---|---|
| `RECOMP_LOG` / `log.filter` | config | a preset, or `<level>[,<cat>:<level>]...` | `quiet` |
| (menu, config) `log.level` | config | a preset: the menu's Logging row | `quiet` |
| (menu, config) `log.<cat>` | config | `preset`, `off`, `error`, `warn`, `info`, `debug`, `trace`: one row per category | `preset` |
| `RECOMP_LOG_MAX_MB` / `log.max_mb` | config | MB per session before only errors and crashes are written; 0 = no cap | 32 |
| `RECOMP_LOG_RING` / `log.ring` | config | lines kept in memory for the crash report; 0 = none | 256 |
| `RECOMP_LOG_KERNEL_FILE` / `log.kernel_file` | config | 1: write `xbox_kernel.log` as today (§9) | 0 (the harness sets 1) |
| `RECOMP_LOG_TIMESTAMPS` / `log.timestamps` | config | 1: prefix session-log lines with ms since boot (§5) | 0 |
| `RECOMP_LOG_LEVEL` | config (alias) | 0-4 | means `kernel:<level>`, one deprecation note |

The filter syntax is `RECOMP_LOG=warn,gpu:debug,kernel:info`. The first
bare level is the base for every category, and each `cat:level` overrides
one category. Unknown names become one `[ENV]` note, like a bad trace key.
`RECOMP_LOG=help` prints the categories and levels. A later entry wins, and
the env wins over `config.toml`, which wins over `config.default.toml`.

**`RECOMP_LOG_LEVEL` against `RECOMP_LOG`.** The table is built in this
order: the base level, then the alias as a `kernel:<level>` term, then
the `cat:level` terms of the filter. So a `kernel:` term in `RECOMP_LOG`
wins over the alias, and a bare base level does not:
`RECOMP_LOG_LEVEL=3 RECOMP_LOG=warn` gives `kernel:debug` and `warn` for
the rest, and `RECOMP_LOG_LEVEL=3 RECOMP_LOG=warn,kernel:error` gives
`kernel:error`.

In `config.toml`, `log.level` and the `log.<cat>` keys are what the menu
writes. `log.filter`, when present, is applied after them, for hand edits.
The resolved table is one array, rebuilt whenever any of them changes.

**Parsing.** enhance_cfg binds each config key to one env id and checks it
against one type (enhance_cfg.c:150-168). A filter such as
`info,gpu:debug` is neither a bool, an int nor a fixed choice, so
`env_bad` would print "is not ..." and drop it. So `log.filter` and
`RECOMP_LOG` are not ordinary bound keys:
- enhance_cfg stores `log.filter` as a plain string with no env binding.
- recomp_log reads `RECOMP_LOG` itself, through `recomp_env`, and parses
  it with its own checker, which reports bad terms as `[ENV]` notes.
- enhance_cfg's source lookup gets one custom case: every `log.*` key
  reports `ENHANCE_SRC_ENV` while `RECOMP_LOG` is set. That is what makes
  the menu rows read-only.
- `log.max_mb`, `log.ring`, `log.kernel_file` and `log.timestamps` are
  plain ints and bools, so they bind as usual.

**Without `XBOXRECOMP_ENHANCE`**, there is no enhance layer, no
`config.toml` and no menu, so the `log.*` keys do not exist. Only the
environment applies there: recomp_log reads the `RECOMP_LOG*` variables
through `recomp_env`, with the same compiled defaults. Every shipped game
builds with the layer on, so this affects only bare toolkit builds and
tests.

Presets:

| Preset | Means | For |
|---|---|---|
| `off` | nothing but the crash sink | a player who wants no file at all |
| `quiet` | `warn` | the player default |
| `info` | `info` | the harness, or a player reporting a bug |
| `verbose` | `debug` | a developer |
| `thorough` | `debug`, plus `kernel:trace,file:trace`, `log.max_mb=256`, and ring 4096 | a bug report the player can't describe |

**The menu** (the user, 2026-11-12: "so they can switch settings through
there") gets a Logging section on the Debug page, under its own header
before "Trace channels":
- **Logging**: a choice row with the five presets. It writes `log.level`.
- **One row per category** (13), each a choice of `preset`, `off`, `error`,
  `warn`, `info`, `debug` or `trace`. Each writes `log.<cat>`, and
  `preset` follows the Logging row. When any category differs from the
  preset, the Logging row shows "custom".
- They are enhance choice items, added with `slot_add` onto
  `PAGE_DEBUG`. That page has only info rows today, plus the "Trace
  channels" header (enhance_menu.c:2888-2926), so these are its first
  choice items. Its draw and input paths gain the choice case that the
  other pages already have. The rows apply live, because the table is
  rebuilt on change, and the footer's Save stores them like every other
  row.
- When `RECOMP_LOG` is set in the environment, the rows are read-only and
  name the variable, the way env-forced settings already are
  (`enhance_cfg_source_of() == ENHANCE_SRC_ENV`).
- A help line under each row says what it changes and where the log is.

The trace keys stay where they are (`RECOMP_TRACE`). They choose *what* to
report, and RECOMP_LOG chooses *how much* of the rest.

## 7. Defaults

**The player** gets `quiet` from the toolkit's compiled default, so a
double-clicked exe is quiet as well as a launched one. A session log holds:
- the boot banner, one `info` line each, forced: game, build, toolkit sha,
  backend, scale, and `RECOMP_LOG`'s value, so that a bug report says how
  it was logged;
- warnings and errors;
- the exit line;
- the crash or `[FATAL]` report with the ring.

The expected size is 2-20 KB a session, against 150-370 KB for the first
5 minutes today (§2.2). The estimate assumes the `[FILE]`/`[PATH]` misses
become debug and only real failures stay warn. No `xbox_kernel.log` is
written for players (`log.kernel_file=0`).
"Disabled", as the user asked, is the `off` preset: an empty log file, apart
from a crash report. The user chose `quiet` as the default (2026-11-12).
With `off`, a player's first bug report would come with nothing, and
warnings cost nothing at their rate.

**The harness** sets `RECOMP_LOG=info` and `RECOMP_LOG_MAX_MB=0`, plus the
trace keys it already sets. Every launcher whose log a parser reads is
covered:
- golden, golden_run, bench, pacing, hudmap and audio_check;
- report.py's `replay_env` (:865), whose replay check parses
  `[PADREC] play ... ended`;
- bench_matrix.py's runs (:2432), which benchdb ingests for `[MEM] exit`.

The cap is off because a harness writes 1.1-4.2 MB a minute with `flip`
on (§2.1, the JSRF and SSX 3 medians are 2.0-2.2), so 32 MB would cut a
long trace after 7-15 minutes, and the parsers read the end of the log. With that, every
default line in §1.3 prints as today, and the goldens see the same lines.
They otherwise run at stock. The CLI sets it before the toolkit knows the
variable: an older toolkit ignores an unknown `RECOMP_*` variable (only the
`RECOMP_TRACE` and `RECOMP_DEBUG` lists check their keys), so the CLI pin
can move first. The harness also sets `RECOMP_LOG_KERNEL_FILE=1`, with
no end date, so `run_game.sh` and benchdb keep their `xbox_kernel.log`.

**Proton and Wine** (bench only; players never get `PROTON_LOG`): when
`PROTON_LOG=1` and the run's env has no `WINEDEBUG`, the bench sets
`WINEDEBUG=+timestamp,+pid,+tid,+threadname,+loaddll,+mscoree`. Proton's
default with `+seh` and `+unwind` is opt-in through a separate knob,
`BENCH_PROTON_SEH=1`. `BENCH_PROTON_LOG` keeps its meaning, the size mode
(`cap`, `full` or `off`; bench/__init__.py:302-304), so the two combine.
The Proton log stays on by default (the user, 2026-11-12), without the
exception tracing. The measured effect is in §2.2. The cap after the run
stays, as a backstop. `run_game.ps1` runs the exe on native Windows with no
Wine, so `WINEDEBUG` and `BENCH_PROTON_SEH` do nothing there; it is not
changed.

## 8. Limits

- **Per site**: `RLOG_EVERY` and `RLOG_BUDGET`, and repeat folding in the
  sink.
- **Per session**: `log.max_mb` (32). Past it, the sink writes one line
  ("log cap reached at N MB; errors and crash reports only from here") and
  then only `error` and the crash sink. `RLOG_FORCE` lines are capped too,
  except under `thorough`, which raises the cap to 256 MB, and except when
  the cap is set to 0.
- **Across sessions** (agreed by the user, 2026-11-12): each launcher
  keeps `LOG_KEEP` sessions, with the default dropping from 10 to 5. Each
  also trims old sessions to 64 MB on every OS; only `launch.sh` does that
  today, under the key `LOG_MAX_MB`. When `xbox_kernel.log` is written
  (`log.kernel_file=1`), it rotates with its session as
  `kernel-<stamp>.log`.
- **Two size keys in one launch.env.** `RECOMP_LOG_MAX_MB` (32) is read by
  the game and caps the live session. The launcher's key caps old sessions
  after the fact. To keep the two apart, the launcher's key is renamed
  `LOG_KEEP_MB` (64), next to `LOG_KEEP`. `launch.sh` still reads
  `LOG_MAX_MB` when `LOG_KEEP_MB` is unset, so an existing launch.env keeps
  working. `launch.env.default` lists the two keys side by side, each with
  a one-line comment saying which log it limits.
- **Crash files**: `crash-<stamp>.txt` (§9) live under the data dir, which
  the launchers do not manage, so the toolkit prunes them. At boot, when
  it prepares the crash path, it deletes all but the newest 5. The
  launchers do not touch them.
- **The crash ring**: `log.ring` lines of `info` and lower, each cut to
  200 bytes, so 256 lines take 51 KB of static memory. On a crash or
  `[FATAL]`, the ring is written after the report, oldest first, under
  "last N log lines". The dump uses `write(2)` (POSIX) or `WriteFile`
  (Windows), with no locks or malloc, as recomp_fatal does now. The
  ring's index is an atomic counter, and a torn line in a dying process is
  acceptable.

## 9. The crash path, the sink and xbox_kernel.log

- **The crash sink**: `recomp_log_crash_write(buf, len)` writes the log
  file's descriptor directly, with `write(2)` on POSIX and `WriteFile` on
  Windows. It holds the stdio log's fd, or stderr's when there is no file.
  It is never filtered or capped, and the games' `crash_printf` and
  `fault_printf` call it.
  - **The write is CRT-free; the formatting is not.** `crash_printf` still
    formats with `vsnprintf` into a stack buffer before it calls the sink.
    That is a CRT call, and after a stack overflow it may itself fault.
    The fixed parts of the report (the header, the code, the address)
    therefore go out first, as preformatted strings through the sink, and
    the formatted detail follows.
  - **Flush order.** The sink and the ring dump write past the stdio
    buffer, so whatever that buffer still holds must reach the file
    first, or the report lands before the lines that led to it. They use
    the order recomp_fatal already uses (recomp_fatal.c:229-239):
    - when `recomp_stdio_flushing_here()` is true, the crash came from
      inside a flush, so no flush is attempted;
    - after a stack overflow (code `0xC00000FD`), only
      `recomp_stdio_flush_from_backstop(250)`, which flushes from another
      thread with a 250 ms limit;
    - otherwise `fflush(stdout)` and `fflush(stderr)`;
    - then the report, then the ring.
- **The crash file** (agreed by the user, 2026-11-12): a Windows exe started
  with no RECOMP_STDIO_LOG (double-clicked, with no launcher) has no stderr,
  so its crash report goes nowhere today. There the sink writes
  `crash-<stamp>.txt` in `logs/` under the exe's data dir (the save dir's
  parent). The name and path are prepared at boot, and the file is created
  with `CreateFileW` only on a crash, so opening and writing it never
  call the CRT (the formatting above still may), and a clean run leaves
  no file. POSIX keeps stderr, which the .app and the
  launchers redirect.
- **Moving the redirect into the toolkit**: `recomp_log_host_setup()` takes
  the redirect and the buffering out of the games' main.c. It is the same
  code in nine copies today (the Windows reopen in append mode, the POSIX
  dup2, then recomp_stdio_buffer), so this is the tracker item's "shared layer
  first" step.
- **xbox_kernel.log is kept and gated** (the user, 2026-11-12: "Yes if
  owned, if toolkit then probably keep it but gate it"). The toolkit writes
  it, so it stays, behind `log.kernel_file`:
  - `0`, the player default: no file. `xbox_log` lines pass the `kernel`
    gate and go to the one session log with their subsystem tag
    (`[FILE]`), so a player's warnings are still in the file they attach.
  - `1`, set by the harness with no end date, and by anyone debugging: the
    file is written as today, with the same format and path, so
    `run_game.sh` and benchdb are unchanged. Its lines are filtered by the
    `kernel` category's level, which is what `RECOMP_LOG_LEVEL` already
    sets.
  - With the file on, the launchers rotate it with the session (§8), so the
    previous crash's kernel log is no longer lost.
  - The per-line `fflush` stays only for `error`. The rest goes through a
    64 KB buffer flushed with the stdio log, which on the Mac is about 5
    times cheaper (§3), and errors still reach the disk before a crash.

## 10. Decisions

- **D1. The default is `quiet` (warn), not `off`.** It is still small,
  keeps warnings, and makes a bug report useful. `off` exists for players
  who want no file at all. (Chosen by the user, 2026-11-12.)
- **D2. Explicit requests print at any level but `off`.** Turning on a
  trace key must not also need a level change, and the harnesses keep
  working.
- **D3. Tags stay as they are.** The category is metadata on the call and
  is not printed, so no parser changes.
- **D4. Thirteen fixed categories**, an enum in the toolkit. Games and mods
  use `game` and `mod`. There are no registrable categories: a filter over
  a fixed set is testable, and nothing needs more.
- **D5. Gate in the header, before the arguments.** This is the only form
  that saves the formatting when there is no file (§3). The gate tests
  the higher of the file level and the ring level, so the ring fills
  under `quiet`. The price is one `snprintf` per `info` line, 0.6 µs
  under Proton, at about 1,000 lines a minute (§3). `debug` and `trace`
  still stop at the gate.
- **D6. One session log for players, plus `xbox_kernel.log` behind a
  gate.** The kernel file is the toolkit's own, so it stays, off for
  players and on through `log.kernel_file=1` for the harness, with no end
  date (the user).
- **D7. The bench sets `WINEDEBUG`** whenever `PROTON_LOG=1`. The Proton
  log stays on by default, without exception tracing, and `+seh` is opt-in
  through `BENCH_PROTON_SEH=1` (the user). Players are untouched, since they never get `PROTON_LOG`.
- **D8. The CLI moves first**, setting `RECOMP_LOG=info`, which old
  toolkits ignore. Then the toolkit default flips, then the games pin it.
- **D9. The menu edits the preset and each category** on the Debug page,
  live and saved (§6), and read-only when the env forces `RECOMP_LOG`.
- **D10. Crash reports always land in a file.** On Windows with no
  launcher, that is `crash-<stamp>.txt` (§9).
- **D11. Limits across sessions:** `LOG_KEEP` 5, and 64 MB per old
  session on every OS, under the launcher key `LOG_KEEP_MB` (was
  `LOG_MAX_MB`, still read by `launch.sh`), so it is not confused with the
  game's `RECOMP_LOG_MAX_MB` (§8).

## 11. Questions answered (the user, 2026-11-12)

- **Q1. The player default:** `quiet` (D1).
- **Q2. A Logging row in the menu:** yes, with the preset and each
  category's level (§6, D9).
- **Q3. xbox_kernel.log:** kept, because the toolkit writes it, and gated:
  off for players, on with `log.kernel_file=1` for the harness and
  debugging, with no end date (§9, D6).
- **Q4. `LOG_KEEP` 5 and `LOG_MAX_MB` 64 on every OS:** yes (§8, D11;
  the key becomes `LOG_KEEP_MB`).
- **Q5. `crash-<stamp>.txt` for a Windows exe with no launcher:** yes
  (§9, D10).
- **Q6. The bench's Proton log:** stays on, without exception tracing (D7).

## 12. Risks

- **The conversion is large** (about 1,550 sites), but mechanical by tag,
  and it can go subsystem by subsystem: unconverted sites keep printing as
  they do now. A pytest lint stops new raw `fprintf(stderr` calls.
- **A harness on an old CLI with a new toolkit** loses the default
  `info` lines (`[ENHANCE]`, `PAD:`). D8's order prevents that. A game's
  `[cli]` pin must reach the CLI release that sets `RECOMP_LOG=info` before
  its toolkit pin passes the flip, and `build-all` and the goldens check
  that.
- **Interplay with the tracker item** (a pacing summary in the player's log):
  that line is `info` in `present`. If the user wants it in player logs,
  it is `RLOG_FORCE` at exit, a single line.
