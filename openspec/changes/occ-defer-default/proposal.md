# occ_ckpt_defer and occ_sema_defer on by default

## Why

`occ_ckpt_defer` (openspec `occ-ckpt-defer`) and
`occ_sema_defer` (openspec `occ-sema-defer`) merged as opt-in
until a per-game A/B. The tracker item ran it (toolkit f3488d41; off / ckpt /
ckpt+sema):

- BLiNX 1, Deck D3D11, stages 1-3: 30.00 flips/s in every arm; settle
  2.0 / 1.25 / 0.30 ms and walk 13.5 / 13.3 / 12.4 ms at 1x (2.5 / 1.65 /
  0.40 and 14.4 / 13.8 / 12.5 at 2x); no KickOff lockstep regression
  (about 41 kicks a flip in every arm).
- BLiNX 2: Deck D3D11 and Metal goldens pass in every arm (Metal also
  with `occ_delay_us=16000`); stage1 settle 1.21 / 0.60 / 0.36 ms, stale
  reads 123 / 38 / 9; LOAD GAME reaches the hub and the flares draw the
  same.
- Burnout 3 at stock (its game default keeps `run_ahead=0`, so only
  `occ_sema_defer` acts): 58.2 flips/s as stock, sema deferred on 2,947
  flips, 0 stale reads. No settle figure and no golden there.
- JSRF, SSX 3, Auto Modellista: no visibility reports, so the keys never
  act.

## What changes

In short: settle fell 3-7x at the same flips/s in BLiNX 1 and 2 (their
goldens pass); Burnout 3 kept its flips/s with no stale reads.

- Both keys are on when unset. `RECOMP_DEBUG=occ_ckpt_defer=0` and
  `occ_sema_defer=0` are the opt-out (a value starting with `0`, or
  `off`, run_ahead's word). An empty value (`occ_ckpt_defer=`) counts as
  unset, as it does for `run_ahead`; under the old opt-in reader it was
  off.
- **Deterministic mode:** unset, both stay off, as `run_ahead` does. A
  defer depends on whether the host GPU has finished a query yet, which is
  wall-clock time, so the order of report and semaphore writes would vary
  run to run. An explicit value still wins there.
- The parsing is one pure helper, `nv2a_occ_defer_on` in
  `nv2a_gr_notify.h`, with gr_notify ctest cases. Design: `design.md`.
- `RECOMP_ENV_HAVE_OCC_DEFER_DEFAULT` lets a game keep a key off with
  `D(OCC_SEMA_DEFER, "0")` while its public toolkit pin predates the rows.
- **Auto Modellista** keeps `occ_sema_defer` off at the game level. It
  asks for no reports, but its Deck race route crashed in every arm of
  the tracker item, and one crash site (guest return `0x001AF6CA`) appeared only with
  both keys on. The tracker item lifts the opt-out once it shows the crash is
  independent of the key.

## Out of scope

The AM crash investigation, the B3 run-ahead hang.
