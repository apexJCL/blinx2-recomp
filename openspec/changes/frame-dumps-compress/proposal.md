# Frame dumps: PNG at the source, a dump budget, heavy output on the PC

Source: the disk assessment (`notes/disk-assessment/report.md`
§3.3).

## Why

The Mac is the workbench, and frame bytes filled its disk twice. A game frame
dumped as BMP is 2 to 4 MB (921,654 bytes at 640x480 and 24 bpp, 3.7 MB at
3x). Golden runs, bench runs, A/B captures and HUD captures dump hundreds of
frames each, and `.bmp` files are 43 GB of `runs/`. The CLI's `frames
compact` already turns BMPs into PNGs after a run. Until then, every byte
still lands on disk as BMP, and every run outside the CLI never gets
compacted. The Mac produced 25 to 30 GB of derived data a day, against the
2026-11-07 rule that heavy data goes to the PC.

## What changes

**Phase 1 (this change, implemented):**

- **Toolkit: one image writer, PNG by default.** Every dumper goes through
  one writer, `src/platform/img_dump.c`:
  - the dumpers: fb_dump, fb_dump_at, the periodic report picture,
    d3d11_dump (`frame_`, `flip_`, `present_`), metal_host_dump, the
    pb_exec A/B `_old`/`_new` pair, the HUD capture's frames, the SDL and
    Metal window shots, FMV frames, the CPU texture images and the
    framebuffer dump;
  - the formats: a lossless PNG (stb_image_write, vendored), or the old BMP,
    pixel-identical, with `RECOMP_DEBUG=dump_format=bmp`. The file's extension
    follows the format.
- **Toolkit: a per-run dump budget.** `RECOMP_DEBUG=dump_budget_mb` caps the
  bytes one process writes through the writer, with the texture dump charged
  too. The default is 2048 on macOS, no cap elsewhere, and `0` means no cap.
  The first refused write prints one `[DUMP] budget:` line, then the run goes
  on without dumps.
- **CLI: every reader takes either spelling.** These already preferred
  `.png`, then `.bmp`: `frames.existing`, the golden readers, hud-map and
  report. They stay as they are. Two pull paths named `.bmp` and now ask for
  both spellings:
  - bench golden's rsync and sftp pulls;
  - report's Windows frame pull.
- **CLI: flags.**
  - `--bmp-frames` (`golden run`, `bench golden`, `hud-map`) now also asks
    the runtime for BMP.
  - `--big-ok` (`golden run`, `hud-map`) lifts the Mac's budget.
  - Both commands report a run that hit the budget.
- **Docs:** `docs/env.md` rows for `dump_format` and `dump_budget_mb`, and
  the dump file names updated.

**Phase 2 (specified here, not implemented):** heavy output on the PC by
default. When the PC is up on Windows, these write to
`D:/bench/scratch/<task>-bench` on `bench host-win`, and the Mac keeps logs,
crops and counts:
- `bench` runs;
- `frames` work;
- `golden run --out`;
- texture dumps;
- pack builds.

A `--local` flag or `XBR_HEAVY=local` keeps a run on the Mac. See design D6.

## What does not change

- Golden verdicts. A PNG dump decodes to the same RGB pixels as the BMP. A
  BMP dump has the same pixels as before. Goldens on Metal and on PC D3D11 are
  the check.
- Golden references, which are already PNG.
- Old runs. Their `.bmp` files stay readable everywhere.
- Bench hosts, the PC and the Deck. They have no default budget.
