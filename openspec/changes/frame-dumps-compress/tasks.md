# Tasks

Phased: phase 1 (PNG at the source, the budget, readers and pulls) is this
change; phase 2 (heavy output on the PC by default, design D6) is a
follow-up item.

## Phase 1

- [x] Toolkit: `third_party/stb/stb_image_write.h` (and `stb_image.h`, read
      by the test only) vendored unmodified at 003501f6, sha256s in VERSION
- [x] Toolkit: `src/platform/img_dump.{h,c}` (PNG or BMP by extension,
      `.tmp` then rename, the alpha rule of `frames compact`, the budget
      with its one `[DUMP] budget:` line); `recomp_env.h` rows
      `DUMP_FORMAT`, `DUMP_BUDGET_MB`
- [x] Toolkit: every dumper through it, names by `img_dump_ext()`:
      nv2a_pb_exec (fb_dump, fb_dump_at, report picture, A/B pair, CPU
      texture images), nv2a_pb_d3d11 (frame_, flip_, present_), Metal
      host dump, hud_capture (picture and JSON name), fb_present
      (framebuffer dump), the SDL and Metal window shots, FMV frames;
      the texture dump charges the budget
- [x] Toolkit: PNG deflate on three writer threads, a 64 MiB bounded
      queue, `img_dump_flush`, drained at atexit, the exit hooks, the
      console handler and SIGINT/SIGTERM (design D3; the first,
      synchronous build halved the PC golden windows' rate)
- [x] Toolkit tests: `tests/img_dump` (PNG round trip through stb_image, the queue and its flush,
      RGB/RGBA rule, BMP bytes, budget, timing of a real dump);
      `tests/hud_capture` expects `.png`; `tests/tex_dump` links the writer;
      `docs/reset-statics.md` classifies the budget's statics
- [x] Review fixes (design D3, D4): writers tried and exits registered
      once each, the no-thread fallback written in place; PNGs charged at
      enqueue (upper bound, settled after the deflate), failed writes and
      tex_dump's failed `.xtd` refunded; writers block only the
      asynchronous signals; the exit hook table at 16, and the D3D11 and
      CPU window exits flush the queue themselves; `dump_budget_mb` whole
      MiB only; `tests/img_dump_sync` (no writer thread)
- [x] CLI: pulls in both spellings (bench golden rsync filters and sftp
      batch, report's Windows pull), `frames.spellings`/`missing`
- [x] CLI: `--bmp-frames` asks the runtime for BMP (`golden run`, `bench
      golden`, `hud-map`); `--big-ok` (`golden run`, `hud-map`); the
      budget line reported after each run
- [x] CLI tests: a runtime (stb) PNG decoded by `frames.decode_png` to the
      generator's pixels, spellings/missing, budget warning, run_env keys,
      the Windows pull asking for both spellings; the bench parity record
      re-recorded for the rsync filters
- [x] cat: `docs/env.md` rows `dump_format`, `dump_budget_mb`; file names
      in the dump rows
- [x] Gates: toolkit POSIX ctests 0 FAIL; CLI pytest + ruff; cat pytest +
      ruff
- [x] Gates: BLiNX 2 Metal golden on the Mac and D3D11 golden on the PC,
      verdicts as on main (all pass, flip counts as main's); dump sizes
      before/after per scenario (design D1)

## Follow-ups

- [ ] Phase 2 (design D6): `heavy.py` (`XBR_HEAVY=auto|pc|local`,
      `XBR_HEAVY_HOST`, `XBR_HEAVY_DIR`), `frames offload`, golden run's
      offload after the check with `--local`, bench keeping a FAIL's window
      on the host with `bench pull-frames`, `--host` for texture dumps and
      pack builds
- [ ] The CPU rasteriser's dumps go through the same writer already; a
      CPU golden check at the next scheduled CPU run (CLAUDE.md)
