# Design: frame dumps compressed at the source

## D1. Format: PNG through stb_image_write

| Option | Size | Readers | Cost |
|---|---|---|---|
| BMP (before) | 100% | everything | none |
| PNG via stb_image_write | 1-91% a frame, 41-76% a scenario (below) | the CLI's stdlib decoder (`frames.decode_png`), every image viewer, the golden refs' own format | 7-35 ms per 640x480 frame, on writer threads (D3) |
| zstd-framed raw | about 10-40% | a new decoder in the CLI, and `zstandard`, which is not in the stdlib | about 2 ms |
| PNG via libpng/zlib | same as stb | same | a new linked dependency on three platforms |

The pick is PNG through stb_image_write, for these reasons:
- No new dependency. stb is already vendored for stb_truetype, at the same
  commit, 003501f6. `stb_image_write.h` is added unmodified and its sha256
  goes in `third_party/stb/VERSION`.
- The CLI reads it with no package. `frames.decode_png` handles filters 0-4,
  RGB and RGBA.
- A person can open a dump with no tooling.
- The golden references are PNG already, so a check compares PNG to PNG.

zstd-raw is faster to write, but it adds a format and a decoder to every
reader, a third-party package to the stdlib-only CLI, and a viewer step for
every person who looks at a frame. The write cost is the one point where it
wins, and D3 takes that cost off the game's threads.

**Measured on real BLiNX 2 dumps** (`tests/img_dump`'s `img_dump_test
FILE.bmp`, Apple M-series, `-O2`):

| Dump | BMP | PNG | Ratio | Write |
|---|---:|---:|---:|---:|
| 640x480 title, loading, flat menus | 921,654 | 9.6-73 KB | 1-8% | about 7 ms |
| 640x480 gameplay with textured, noisy scenes | 921,654 | 270-341 KB | 29-37% | 18-24 ms |
| 854x480 Metal host dump | 1,230,774 | 127 KB | 10.4% | 12 ms |

**Per golden scenario** (Metal on the Mac, `golden run --keep-frames`, every
dumped flip of the `fb_dump_at` windows; the BMP run used `--bmp-frames` on
the same build):

| Scenario | BMP | PNG | Ratio | Per frame |
|---|---:|---:|---:|---:|
| attract | 127.2 MB (138 files) | 55.9 MB (127) | 44% | 440 KB |
| stage1 | 302.3 MB (328) | 231.1 MB (326) | 76% | 709 KB |
| story | 556.7 MB (604) | 232.3 MB (600) | 42% | 387 KB |
| all | 986.2 MB | 519.3 MB | 53% | |

On the PC (D3D11, `bench golden --keep-frames`), the walker's `flip_` and
the back buffer's `frame_` dumps are compared with the BMPs they replace:
921,654 bytes for a 24-bit flip and 1,228,854 for a 32-bit frame.

| Scenario | Files | BMP | PNG | Ratio |
|---|---:|---:|---:|---:|
| attract | 215 | 212.0 MB | 108.1 MB | 51% |
| stage1 | 434 | 418.1 MB | 301.4 MB | 72% |
| story | 726 | 694.6 MB | 283.3 MB | 41% |
| all | 1375 | 1324.7 MB | 692.8 MB | 52% |

BLiNX 2's gameplay textures are noisy, and stb's deflate is a plain one,
so a textured frame keeps most of its size. The saving is half, not the
tenfold of a flat menu. The cap (D4) is what bounds the disk. A stronger
deflate (zlib, or a tuned one) would gain perhaps another 10-20%, and it
is not worth a dependency here.

Every one decodes to the same pixels: the test checks it, and so does
the CLI's decoder. stb at its default level 8 already uses one adaptive
filter per row. Lower levels and forced filters changed the time by
less than 15% and grew the files, so the defaults stay.

**Pixels are equal by construction.**
- The writer turns B, G, R(, X) rows into R, G, B(, A) and hands them to
  stb. There is no colour conversion, no gamma chunk and no premultiply.
- The fourth byte is kept only when some pixel has it non-zero. This is
  the rule `frames compact` uses, so a dumped PNG and a compacted BMP of
  the same frame decode alike, RGBA or RGB. Two exceptions:
  - The D3D11 back-buffer dumps pass `IMG_DUMP_ALPHA`, as their 32-bit BMPs
    kept alpha before.
  - Every other 32-bit source drops it, as its 24-bit BMP did.
- `golden.read_png` drops alpha before it compares, as `read_bmp` did.
  Verdicts therefore cannot move.

## D2. Default on

`dump_format` defaults to `png`. This is not an enhancement and changes no
game behaviour. It changes only how a debug file is encoded. The project's
"opt-in, default off" rule protects stock play and stock frames. No player
build writes dumps, and the pixels in a dump are the same. A default of
`bmp` would leave the disk problem unsolved until each caller opted in.

`dump_format=bmp` and the CLI's `--bmp-frames` are the opt-out:
- for a tool that wants raw BMP;
- to rule the writer threads out of a timing question (D3).

## D3. The deflate runs on writer threads

The first build wrote synchronously, and the goldens showed the cost:
- A PNG costs 7 to 35 ms on the thread that dumps it: the walker's flip, or
  the present for d3d11_dump. That is more than a 60 Hz flip (16.7 ms).
- On the PC (D3D11, idle host), attract-title ran at 29.0 fps against a
  58.3 reference, and story-menu at 32.0 against 59.4. Both were
  INCOMPLETE on the pace check.
- stage1 and story missed their flip floors (FAIL-RUN).
- main's last PC goldens passed all three scenarios (pc-golden-988,
  pb-batch-cost).

So `img_dump_write` only repacks the pixels for a PNG, which takes about
1 ms (0.2 ms measured for 640x480). It then queues them:
- Three writer threads do the deflate and the `.tmp`/rename. Together they write about 100 frames a second, so a
  60 Hz window keeps up.
- The queue is bounded at 64 MiB of pixels. Past that the dumper waits, so
  a long every-flip dump slows the run rather than dropping frames.
- A BMP (`dump_format=bmp`) is still written before the call returns.
- When no writer thread starts (`pthread_create` or `CreateThread`
  fails), the first PNG says so in one line and every PNG is written on
  the dumping thread, as a BMP is. The threads are tried once and the
  exits below are registered once, under their own flag, so a retry can
  never register a drain twice (a second SIGINT handler saved over
  itself would re-raise for ever).

The cost of a queue is what is still in it when the process ends. Every
exit that runs code drains it, with `img_dump_flush`, bounded at 5 s:
- **atexit.**
- **The window's exit hooks:** the Win32 windows end with ExitProcess,
  which skips atexit. The hook table holds 16 (it held 8, and about ten
  registrants exist, img_dump's added last and lazily). The D3D11
  window's WM_CLOSE (how `RECOMP_WINDOW_QUIT_AFTER` ends a bench run) and
  the CPU window's close also call `img_dump_flush` themselves, so the
  drain never depends on a free slot. A full table prints one stderr line
  per hook left out.
- **The Windows console handler.**
- **SIGINT and SIGTERM on POSIX:** this is how `golden run` stops a run,
  3 flips after the last frame it needs.
  - The handler waits only on an atomic count, with nanosleep, so it is
    async-signal-safe.
  - The writers block the asynchronous signals (INT, TERM, HUP, QUIT,
    PIPE, USR1, USR2), so the handler never runs on one and waits on
    itself. The faults (SEGV, BUS, FPE, ILL) stay open: a crash in the
    deflate still reaches recomp_fatal's `[FATAL]` line.
  - It then restores the previous handler (mem_stats' exit line, SDL's,
    or the default) and raises the signal again, so the stop means what it
    did.

A hard kill loses what was still queued. One case is the PC bench's
`taskkill /F` at the time limit. The golden windows end seconds before
that limit, and the backlog is a few frames. Any frame that was lost
shows as "was not dumped" from `frames.missing`, and the check says
INCOMPLETE. It is never read as a wrong pixel.

Each file is written as `path.tmp`, then renamed (`MoveFileExA` with
replace on Windows). A poller reading the dir never sees half a PNG. This
matters more now that encoding takes longer than the old `fwrite`.

## D4. The budget

`RECOMP_DEBUG=dump_budget_mb`:
- The default is 2048 on `__APPLE__` and 0 (no cap) elsewhere. The PC
  and the Deck have the room. The Mac is the workbench, and the rule
  (CLAUDE.md, Disk) is that a run over 2 GB there needs the user's word.
- Every byte written through `img_dump_write` is charged with a CAS on
  one 64-bit counter, so concurrent dumpers cannot overshoot.
  - A BMP is charged its exact size before the file is opened.
  - A PNG is charged when it is queued, at an upper bound of its size
    (the pixels plus a filter byte a row, times 9/8 for stb's fixed
    Huffman codes, plus 1 KiB). The writer refunds the difference once the
    deflate knows the size. So a 1 from `img_dump_write` means the file
    will land, and a record that names it (`hud_capture`, the D3D11
    `dumped` line) names a file that exists.
  - A write that fails (an I/O error, a failed deflate) is refunded, as is
    a texture dump whose `.xtd` or sidecar could not be written.
- The texture dump (`tex_dump`) charges its `.xtd` bytes against the same
  counter, after its own `tex_dump_max_mb` check.

**What happens at the cap.** The run is not killed: a crash or a hang
still gets its log. The first refused write prints this line once:

    [DUMP] budget: <used> MiB written or queued, the run's cap is <cap> MiB (RECOMP_DEBUG=dump_budget_mb); no further dumps (those queued are still written)

After that, every dump is skipped. PNGs already queued were charged when
they were queued, so they are written.

The value is whole MiB. Anything else (`2G`, `1.5`) keeps the default
with a warning line: `atol` would have read `2G` as 2 MiB.

**How the CLI uses it.** `golden run` and `hud-map` read the line from
`game-stdio.log` after each run and print a warning that names `--big-ok`.
`--big-ok` sets `dump_budget_mb=0` for the run.

**How the size is enforced.** The written size is counted exactly once
each file is settled (a queued PNG is counted at its bound until then):
every image byte goes through the writer. Logs, traces, saves
and the HDD copy are not counted. They are small, apart from the HDD seed
copy, which is an APFS clone and costs nothing until it is written.

**Why the default is safe.** A golden run's `fb_dump_at` windows are 130 to
600 PNGs a scenario, 56 to 232 MB (D1), far under the cap. Only an
every-N-flips dump, an A/B session, or a texture dump of a long run reaches
it.

## D5. CLI readers and pulls

The readers already took both spellings when `frames compact` arrived:
- `frames.existing(path)`: the `.png` if it exists, else the given path;
- the golden readers (`frame_path`, `flip_path`, `read_image`,
  `IMAGE_SUFFIXES`, `FLIP_NAME_RE`);
- hud-map's `Frame`, `_FRAME_BMP` and the sheet's `FLIP_RE`.

The hud capture's JSON keeps its key `"bmp"`, so old captures still parse.
Its value is now the name actually written, for example
`frame_00002.png`.

The pulls asked the host for `.bmp` names and now ask for either:
- **Bench golden on a POSIX host:** rsync with an `--include` per name in
  both spellings plus `--exclude=*`, in place of the one-file pulls and
  `--files-from`. With `--files-from`, the spelling the run did not write
  would be an rsync error, rc 23.
- **Bench golden on Windows:** both spellings go into the sftp batch, which
  already skips misses with `-get`.
- **Both bench pulls:** what is missing is decided by `frames.missing` on
  the Mac side, either spelling counting.
- **report:** the Windows frame pull lists `*.png` and `*.bmp`.

`frames.after_run` still compacts any BMPs a run left. A new toolkit
leaves none, but an older toolkit does, and so does a `--bmp-frames` run
that is then compacted by hand. benchdb's slim suffixes stay `.bmp` and
others. A PNG is the compact form, and curated PNGs live in `runs/`, so
slim does not take PNGs.

## D6. Phase 2: heavy output on the PC (not in this change)

The 2 GiB budget stops the Mac filling. The goal of §3.3 is that heavy work
does not run on the Mac at all. Phase 2:

- `xboxrecomp_cli/heavy.py` gives one answer to "where does heavy output
  go?":
  - `XBR_HEAVY=auto` (the default): the PC when
    `ssh -o ConnectTimeout=3 bench host-win ver` answers within 5 s, else
    local;
  - `pc`: the PC, or an error if it is down;
  - `local`: the Mac;
  - the host and dir come from `XBR_HEAVY_HOST` (default `bench host-win`) and
    `XBR_HEAVY_DIR` (default `D:/bench/scratch`), with `<task>-bench` under
    it.
- **bench**: already runs on the PC or the Deck. Only what comes back
  changes:
  - the logs, golden.txt and the verdict images come back;
  - a FAIL's full frame window stays on the host;
  - `bench pull-frames STAMP` fetches it on demand.
- **golden run, `--out`**: the Mac's game writes locally. Only the pruned,
  compacted result stays on the Mac. With the PC up, `--out`'s frames are
  moved there by `frames offload` after the check, and the Mac keeps
  golden.txt and the logs. `--local` keeps them.
- **frames, texture dumps and pack builds**: `frames compact`/`offload`, the
  `tex_dump` dir and `enhance hud`/pack builds take a `--host` with the
  `heavy` default, as `bench` does with `BENCH_BUILD_HOST`.
- The disk guard of §3.4 (refuse under `[disk] min_free_gb`) is separate,
  and so is that spec.
