# Design and results

## Method

- **Host:** the Linux/Proton host, Ryzen 7 3700X, tuned `balanced-bench host` (unchanged).
- **Build:** Proton D3D11, llvm-mingw with `-gcodeview -gline-tables-only`.
  - base `acd93e2c4ff9`: toolkit 15f6505e, cat fdd80b25;
  - new `9d87b218d2c3`: the same plus toolkit `ITEM/x86-decode`.
- **Run:** `blinx2 bench pacing --scen stage1`, alternating A and B.
  - A = `RECOMP_FLIP_LOG=1` (stock clock: the walker core idles near
    2 GHz between kicks);
  - B = A + `RECOMP_DEBUG=kick_nap=spin` (the core held near 4 GHz,
    the tracker item).
- **Figures:** `[PB-PERF]` means over flips 1500-2400, ms a flip.
- **Profile:** `RECOMP_TRACE=prof=500` over game time 50-80 s, symbolised
  per line (`notes/ITEM/walker.py`), walker thread `nv2a-ack` only.

## Where decode goes (base profile)

| measure (ms a flip) | stock | spin |
|---|---|---|
| all decode code (`src/kernel/nv2a_*`) | 4.55 | 2.41 |
| `nv2a_pb_exec_method` | 1.35 | 0.72 |
| `nv2a_pb_scan` | 0.81 | 0.41 |
| `vsh_method` | 0.34 | 0.24 |
| `nv2a_pb_exec_run` | 0.26 | 0.10 |
| `nv2a_ff_method` | 0.16 | 0.11 |
| `exec_method` entry and exit | 0.32 | 0.21 |
| `exec_method` prologue checks (traces, prim, fence) | ~0.57 | ~0.25 |
| DRAW_ARRAYS index loop | 0.24 | 0.15 |
| scan: `exec_run` eligibility test | 0.20 | 0.08 |

The rest of decode is spread over vertex decode, hashing, merge and
constant fills, none above 0.45 ms. The flip-log stdio cost (1.8 ms before
The tracker item) is gone.

## Candidates, costed before building

The bar is a few percent of walk: about 0.23 ms at full clock (walk
7.5 ms), 0.30 ms at stock (9.9 ms).

| candidate | what it removes | estimate, full clock | estimate, stock |
|---|---|---|---|
| dispatch table | prologue checks, vsh/ff range chains | ~0.3 ms (~4 %) | ~0.5-0.6 ms |
| scan-once / batched exec | per-word call and static reloads | ~0.2-0.3 ms (~3 %) | ~0.4 ms |
| range DRAW_ARRAYS | the index expansion | ~0.13-0.15 ms (~2 %) | ~0.22 ms |
| all three | | ~0.45 ms (~6 %) | ~0.8-1 ms |

Each is a large change for its share: the table rewrites the method
switch, scan-once changes the walk's contract with the executor, and a
range draw record touches every backend's index path. So only the cheap,
behaviour-neutral core of each was prototyped (proposal.md): the traces
gated off the hot path, the DRAW_ARRAYS bulk fill, and the scan header in
locals.

## Results

Profile, one run an arm:

| measure (ms a flip) | base stock | new stock | base spin | new spin |
|---|---|---|---|---|
| all decode code | 4.55 | 3.66 | 2.41 | 2.12 |
| `nv2a_pb_exec_method` | 1.35 | 0.96 | 0.72 | 0.68 |
| `nv2a_pb_scan` | 0.81 | 0.56 | 0.41 | 0.32 |

Plain series, 3 runs an arm, median (range):

| exe | arm | walk | draw | decode | settle | pacing p95 |
|---|---|---|---|---|---|---|
| base | stock | 9.56 (9.51-9.92) | 4.40 | 4.14 (4.08-4.31) | 0.99 | 33.44 |
| new | stock | 9.26 (9.21-9.46) | 4.50 | 3.96 (3.82-3.99) | 0.90 | 33.43 |
| base | spin | 7.17 (7.03-7.38) | 2.93 | 2.23 (2.16-2.27) | 2.05 | 33.38 |
| new | spin | 7.15 (7.00-7.28) | 3.01 | 2.10 (2.02-2.12) | 2.01 | 33.38 |

- **Stock:** decode -0.18 ms, walk -0.30 ms (-3 %). The profile shows more
  (-0.9 ms of decode code), since it samples on-core time at the low clock.
- **Full clock:** decode -0.13 ms (-6 % of decode); walk within noise.
- Pacing is locked at 30 fps either way; flips/s unchanged.

## Verdict

- **Go** for the prototype as a small, behaviour-neutral cleanup: it takes
  0.13-0.18 ms of decode and about 3 % of walk at the stock clock, at no
  cost to the default path.
- **No-go** for the dispatch table, scan-once and range DRAW_ARRAYS on x86.
  The prototype already took the part of each that was cheap. What is left
  is about 0.3 ms at full clock (4 % of walk) for three invasive changes,
  under the bar per change. The x86 gap to the Mac is mostly clock and the
  host (2.4 ms of 4.4 is the clock), not the decode's structure.
- **Deck:** decode 3.8-4.0 ms at its own clock, about 1.6x the Linux/Proton host at full
  clock. Expected saving of this patch there: about 0.2-0.3 ms a flip;
  of the three structural changes on top, about 0.5 ms of a 8.9 ms walk.

Raw logs and profiles: `runs/ITEM-bench/` (never committed).
