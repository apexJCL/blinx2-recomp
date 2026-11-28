# Tasks

Spike:
- [x] Inventory every log source and its gate (design.md §1)
- [x] Measure volume per minute per source: the bench-logs store (2,489
      runs over 7 games) and the Linux/Proton host runs of BLiNX 2 and JSRF (§2)
- [x] Measure the cost of a filtered-out and a written line on the Mac and
      under Proton (§3)
- [x] Find what sets `WINEDEBUG=+seh` (§2.3)
- [x] Propose the split, defaults, limits and phases (§4-§9)
- [x] File the implementation items under the tracker item; open questions on
      the item (answered by the user, 2026-11-12: design.md §11)

Phase 1, CLI first, since old toolkits ignore the variables (one item):
- [ ] Bench `run_game.sh`: set `WINEDEBUG` (D7) whenever `PROTON_LOG=1`,
      unless the run's env sets it. A new knob, `BENCH_PROTON_SEH=1`,
      keeps Proton's own default (`+seh`, `+unwind`); `BENCH_PROTON_LOG`
      stays the size mode (cap/full/off). `run_game.ps1` is native Windows
      with no Wine, so it is unchanged.
- [ ] Tests: `test_bench_cli.py` (the `BENCH_PROTON_LOG` cases near :491
      keep cap/full/off; new cases for `BENCH_PROTON_SEH` and the
      `WINEDEBUG` default), and `tests/testdata/bench_parity.json` gains
      the new env keys so the sh/ps1 parity check passes
- [ ] golden, golden_run, bench, pacing, hudmap, audio_check, report.py's
      `replay_env` (:865, `[PADREC] play ... ended`) and bench_matrix.py's
      runs (:2432, `[MEM] exit` for benchdb) set `RECOMP_LOG=info`,
      `RECOMP_LOG_MAX_MB=0` and `RECOMP_LOG_KERNEL_FILE=1` (no end date)
      unless the scenario or BENCH_ENV sets them; tests check the env the
      game gets
- [ ] Docs: the harness env table (`docs/commands.md`)

Phase 2, toolkit API (one item, the largest):
- [ ] `src/platform/recomp_log.{h,c}`: categories, levels, the byte table,
      `RLOG`, `RLOG_EVERY`, `RLOG_BUDGET`, `RLOG_FORCE`, the sink (the stdio
      log through recomp_stdio), the boot banner, repeat folding, the size
      cap, the ring, and the crash sink (`recomp_log_crash_write`, no locks
      or malloc in the write)
- [ ] The gate table holds max(file level, ring level) per category; the
      sink checks the file level and sends lines above it to the ring only
      (§5, D5)
- [ ] Thread safety (§5): folding state under the sink mutex, format
      before the lock; the cap counter an atomic `fetch_add` with a
      one-shot `capped` flag; the ring index atomic
- [ ] env rows `LOG` (config: the filter), `LOG_MAX_MB`, `LOG_RING`,
      `LOG_KERNEL_FILE`, `LOG_TIMESTAMPS`; `RECOMP_LOG_LEVEL` is kept as an
      alias for `kernel:<level>`, applied after the base level and before
      the filter's `cat:level` terms (§6); the presets; parse errors are
      `[ENV]` notes
- [ ] `log.timestamps`: ms since boot from the monotonic clock on
      session-log lines, off by default
- [ ] enhance layer (only with `XBOXRECOMP_ENHANCE`; without it only the
      env applies): `log.filter` as an unbound string, parsed by
      recomp_log's own checker, not enhance_cfg's typed binding;
      `log.max_mb`, `log.ring`, `log.kernel_file`, `log.timestamps` bound
      as usual in `config.default.toml`; `log.level` and `log.<cat>` for
      the menu; every `log.*` key reports `ENHANCE_SRC_ENV` while
      `RECOMP_LOG` is set (the menu rows are a separate item, §6)
- [ ] `xbox_log()` becomes a shim over the `kernel` gate. `xbox_kernel.log`
      is kept, written only with `log.kernel_file=1` (default 0), in
      today's format and path; otherwise its lines go to the session log.
      `fflush` per line only for errors
- [ ] `recomp_fatal` and the death hooks dump the ring and write through
      the crash sink, after recomp_fatal's flush order (§9): no flush
      inside `recomp_stdio_flushing_here()`, the backstop flush (250 ms)
      after `0xC00000FD`, else `fflush` of both streams
- [ ] Windows with no RECOMP_STDIO_LOG: the crash sink writes
      `logs/crash-<stamp>.txt` under the data dir (path prepared at boot,
      `CreateFileW` only on a crash); the toolkit prunes them to the newest
      5 at boot

Menu (one item, after the API):
- [ ] Debug page, a "Logging" header before "Trace channels": a preset
      choice row (`log.level`, showing "custom" when a category differs)
      and 13 category rows (`log.<cat>`: preset/off/error/warn/info/debug/
      trace), live, saved by the footer, read-only with the env name when
      `RECOMP_LOG` is set; help lines; a menu ctest for the round trip.
      These are the Debug page's first choice items (it has info rows only
      today), so its draw and input paths gain the choice case
- [ ] ctests: filter parse, gate per category and level, explicit-request
      override, budget and rate limit, repeat fold, cap and the line after
      it, the ring filling under `quiet`, the `RECOMP_LOG_LEVEL` precedence,
      concurrent writers (fold, cap, ring), the ring order after a wrap,
      the flush order before a crash write, a crash write from a signal handler
      (POSIX) and a VEH (Windows cross-build run under Wine in CI where
      available)
- [ ] Micro-benchmark ctest: a filtered-out `RLOG` is under 2 ns on the
      build host (a guard, not a gate on CI hosts)

Phase 3, call sites by subsystem (one item each or batched, mechanical):
- [ ] kernel (`[KERNEL]`, `[HEAP]`, `[CS]`, `[FILE]`, `[PATH]`, `[BRIDGE]`,
      `[THREAD]`...), nv2a and pushbuffer (`[GPU]`, `[PB*]`, `[NV2A]`),
      d3d11 and metal (`[d3d11]`, `[metal]`, `[D3D11*]`, `[SHADER]`), present
      and video, apu and audio, usb and input, enhance, mods (`api_log`
      becomes category `mod` at info; mods get `log_level()` in a new
      version 11 block of the mod API, with `XBOX_MOD_API_VERSION` 10u to
      11u), menu
- [ ] Each line's level from §5's table; trace-key lines use `RLOG_FORCE`
- [ ] A `tools/` lint (pytest) that fails on a new raw `fprintf(stderr`
      under `src/` outside the allow-list (the crash and pre-init paths)

Phase 4, games (ties to the tracker item):
- [ ] Toolkit `recomp_log_host_setup()`: the RECOMP_STDIO_LOG redirect (the
      Windows reopen and the POSIX dup2), recomp_stdio_buffer, and the
      notes flush. Every game's `host_stdio_setup` copy is replaced by it.
- [ ] Each game's crash printer (`crash_printf`; `fault_printf` in b3)
      writes through the crash sink, unfiltered; the fixed header goes out
      before the `vsnprintf`-formatted detail, which may fault after a
      stack overflow (§9)
- [ ] Game-side `printf` and `fprintf(stderr)` move to category `game`;
      cat's mods move to the mod API's log
- [ ] Goldens per game on the Linux/Proton host D3D11 and Metal (the harness sets
      `RECOMP_LOG=info`, so there must be no change)

Phase 5, packaging and wizard (one item):
- [ ] `launch.env.default.{windows,macos,steamos}`: a commented
      `# RECOMP_LOG=info` line with a one-line note; `LOG_KEEP` 5; the two
      size keys side by side, each commented: `RECOMP_LOG_MAX_MB` (the live
      session, read by the game) and `LOG_KEEP_MB` (old sessions, read by
      the launcher)
- [ ] Windows `launcher.c` and the macOS launchers: apply `LOG_KEEP_MB` (64)
      to old sessions, as `launch.sh` does; `launch.sh` renames its
      `LOG_MAX_MB` to `LOG_KEEP_MB` and still reads the old name when the
      new one is unset; rotate `xbox_kernel.log` with the sessions when it
      exists (crash files are the toolkit's, Phase 2)
- [ ] Bug-report template (`.github/ISSUE_TEMPLATE/bug_report.yml`, the
      log field near :158, which asks for `xbox_kernel.log` today):
      "set `RECOMP_LOG=thorough` in launch.env (or Logging: thorough in the
      menu), reproduce, attach logs/", and drop the `xbox_kernel.log` ask,
      since players no longer get that file; the same in each game repo's
      template
- [ ] Wizard: no default change (it writes no game env); its help text
      names the logs folder and the menu row

Docs:
- [ ] `docs/env.md` rows for `RECOMP_LOG`, `RECOMP_LOG_MAX_MB`,
      `RECOMP_LOG_RING`, `RECOMP_LOG_KERNEL_FILE`, `RECOMP_LOG_TIMESTAMPS`,
      and the alias and precedence note on `RECOMP_LOG_LEVEL`; the
      settings-file section gains `log.*` (enhance builds only); the
      Launcher section notes `LOG_KEEP_MB` (was `LOG_MAX_MB`) on every OS,
      next to `RECOMP_LOG_MAX_MB`
- [ ] Toolkit `docs/`: a logging page (categories, levels, filter syntax,
      macros, what a harness must set)
