# Design: walker merging under Hor+ for fixed-function batches

## Choice: ask the backend's placement gate, per batch

The tracker item named two options:

1. Join a batch only when its aspect class matches, by asking the
   backend's helper.
2. Hand the backend the batch boundaries, so it places each batch's range
   of a merged list on its own.

Option 1 is the one taken. The tracker item had already built it for program
batches (`merge_placed`, asked at END), so this change only extends it.

Option 2 would mean a per-range placement pass in both backends, each
range's vertices scanned again, and a new interface between the walker
and the backends. It would win only where the batches of one run are
placed differently, and the rd12 numbers below show no such case:
the snow merges as well at 16:10 as at 4:3.

## What the gate asks

`merge_placed(program)` answers whether the batch drawn now would be
placed the same from any of its vertices (Metal: `vs_cache()`; D3D11:
`vertex_shader(program)`, run synchronously on the walker's state through
`WORK_INT`). Both read the walker's current vertex-program state
(`nv2a_pb_vsh_state()`).

For a fixed-function batch, that state is the title's last program until
`ff_begin` puts the synthesised one in place at the draw. So `merge_on`
now calls `ff_begin(1)` (a probe: it bumps no draw counters), asks
`merge_placed(1)`, and then calls `ff_end()`. Both gates refuse a batch
with depth off before they look at the program, so `merge_on` refuses
those first and skips the probe (the HUD, the sprites and most 2D):

- `ff_begin` returns 0 when the batch would not go through a synthesised
  program (`pb_ff=0`, no composite matrix, a program transform mode). It
  is asked with 0, as before.
- It returns -1 when the program is too long. The batch is not held,
  because the draw skips it.
- Otherwise the gate sees the program the draw will use.

The rest of the walker state is untouched, because `ff_end` puts back the
stream's program dwords. The ctest checks `prog_dwords` and `batches_ff`
after the question.

## Measurements

BLiNX 1 rd12 (stage 2 snow) at 2x, on the user's save
(`ITEM-texpack-bench/inputs/save-user`) with route `D:\bench\archive\ITEM/route-rd12.txt`.
Only level flips are counted: 12 s after the stage opens, batches ≥ 1000
(`D:\bench\archive\ITEM/tools/perf.py`). Every run held 30 flips/s, so walk ms is
the figure that moves.

| host | toolkit | aspect | merge | walk p50 ms | draw p50 ms | batches/draw |
|---|---|---|---|---|---|---|
| Metal | 13c00d1d | 16:10 | on | 4.49 | 1.39 | 6.42 |
| Metal | 13c00d1d | 16:10 | off | 7.96 | 4.23 | 1.00 |
| Metal | 13c00d1d | 4:3 | on | 4.32 | 1.35 | 6.43 |
| D3D11 PC | 13c00d1d | 16:10 | on | 9.83 | 2.64 | 6.42 |
| D3D11 PC | 13c00d1d | 16:10 | off | 15.83 | 9.37 | 1.00 |
| D3D11 PC | 13c00d1d | 4:3 | on | 9.50 | 2.42 | 6.42 |
| Metal | 31ab9eeb | 16:10 | on | 4.22 | 1.40 | 6.45 |
| Metal | 31ab9eeb | 4:3 | on | 3.90 | 1.36 | 6.45 |
| D3D11 PC | 31ab9eeb | 16:10 | on | 9.67 | 2.72 | 6.38 |
| D3D11 PC | 31ab9eeb | 16:10 | off | 15.49 | 9.32 | 1.00 |
| D3D11 PC | 31ab9eeb | 4:3 | on | 9.48 | 2.44 | 6.43 |

These runs are wall-timed, so the before and after rows differ by run
noise (about 0.3 ms walk), not by the change.

So the tracker item already gives BLiNX 1 the merge speed-up in widescreen. All
rd12 batches draw through a program (D3D11 `prog` equals `batches`). The
fixed-function gap closed here does not show in BLiNX 1. It matters to a
title that draws settled 3D fixed-function geometry under Hor+ or
`render.snap_2d`.

## Frame match

Wall-timed routes drift between runs, so the frames compared come from a
replay. One run recorded the route as a poll-clocked pad script
(`pad_record`, `pad_clock=poll`, anchor `rd12`, `D:\bench\archive\ITEM/rec/rd12.pad`).
It was replayed with `deterministic`, `RECOMP_GUEST_LOCK=1` (BLiNX 1 runs
without the guest lock, so its deterministic scheduler is off until this
is set) and `pad_quit`, dumping flips 2000, 3000, 4000 and 5000. Flips 2000
to 4000 are a 3D scene of about 15.5k batches, which merging cuts to
about 1840 draws. Flip 5000 is in rd12, with 7220 batches cut to 1156 draws.

- Metal, 16:10, merging on against `pb_merge=0`: mae 0.000 on all four
  flips, at most 0.0003% of pixels past tolerance, and max 10 levels on a
  few pixels.
- Metal, 4:3, 13c00d1d against 31ab9eeb: byte-identical.
- Metal, 16:10, 13c00d1d against 31ab9eeb: byte-identical at flips 2000
  to 4000, and mae 0.000 (max 3 levels) at 5000, with the same draws
  (1156).
- D3D11 (PC, native Windows), 16:10, merging on (1156 draws at flip 5000)
  against `pb_merge=0` (7220 draws): byte-identical on all four flips.

## JSRF: fixed function under Hor+

JSRF's title city draws through fixed function. Runs: the title
attract with no input on the golden hdd seed, 16:9 Hor+ at 2x, the city
flips only (flip 2470 on, 150+ batches; `D:\bench\archive\ITEM/tools/jsrf_perf.py`).

The probe path runs: in the city the gate is asked with the synthesised
program in place, and it says yes to about 55% of the batches. The other
45% are batches longer than 256 indices, which never join. Even so, no
two batches merge, at 16:9 or at stock 4:3, on either exe. A held batch
is always ended by a state method before the next batch arrives. The top
ends are texture offset `1B00`, `1B40`/`1B4C`, material `0A60`, `03D0`
and `1EA4`. A diagnostic count over a 75 s run found 395697 chains of one
batch, none of two or more, and no `nv2a_merge_add` refusals. So JSRF
cannot show the rise this change gives BLiNX 1. It shows what the probe
costs where it never pays off.

| host | exe | walk ms p50 / mean | draw ms mean | batches/draw | flips/s |
|---|---|---|---|---|---|
| Metal (Mac) | 13c00d1d | 6.38 / 6.47 | 2.62 | 1.00 | 59.9 |
| Metal | a332eedf | 6.40 / 6.49 | 2.61 | 1.00 | 59.9 |
| Metal | a332eedf `pb_merge=0` | 6.35 / 6.45 | 2.61 | 1.00 | 59.9 |
| D3D11 (PC, native) | 13c00d1d | 6.13 / 6.36 | 2.08 | 1.00 | 59.9 |
| D3D11 | a332eedf | 6.17 / 6.34 | 2.04 | 1.00 | 60.0 |
| D3D11 | a332eedf `pb_merge=0` | 6.19 / 6.34 | 2.06 | 1.00 | 60.0 |

The probe's cost is within run noise: under 1% of walk ms. A second Metal
run of a332eedf gave 6.50 / 6.64.

Frames: deterministic runs (`deterministic`, `RECOMP_GUEST_LOCK=1`) dumped
at flips 2700, 3300, 3900 and 4500, merging on against `pb_merge=0`.
D3D11 (1708x960) is byte-identical on all four. On Metal, 3300 and 3900
are identical. 2700 differs in 3 pixels (max 8), and 4500 differs in 1
pixel, the same pixel by which two merge-on runs differ from each other.
That is run noise, not merging.

## Risks

- A wrong "yes" from the gate would place a merged list by the wrong
  vertices. The gate is the same one the title-program batches use.
  The frame match below compares Hor+ with merging against `pb_merge=0`.
- The probe is a full swap, not one cache hit. `ff_begin(1)` copies the
  synthesised program into the `prog` slots and its light constants into
  the top `NV2A_FF_LC_ROWS` rows, then `ff_end` copies the stream's back.
  `consts_gen` goes up twice, so the backend's constant upload sees the
  rows as changed. On a cache miss the probe builds and caches the
  program and bumps `ff_programs`; the draw after it then hits. Depth-off
  batches skip the probe, which leaves 3D fixed-function batches under
  Hor+ paying for it.
- The FF cache key leaves out the composite matrix. An orthographic
  fixed-function pass with depth on therefore shares the 3D answer. The
  gate still checks the program it is shown; see the follow-up in tasks.
