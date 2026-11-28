# Design

The defer mechanics are unchanged; they are in `occ-ckpt-defer/design.md`
and `occ-sema-defer/design.md`. This change only decides how each key's
value is read.

## The reader

`nv2a_occ_defer_on(value, deterministic)` in `nv2a_gr_notify.h` is pure,
so the gr_notify ctest covers it without a backend:

| value | normal | deterministic |
|---|---|---|
| unset, or empty (`key=`) | on | off |
| starts with `0`, or `off` | off | off |
| anything else (`1`, bare `key`) | on | on |

- **Empty counts as unset**, as it does for `run_ahead`
  (`nv2a_run_ahead_depth`). The old reader, `recomp_env_on`, read it as
  off. Nothing relied on that, because the keys were opt-in.
- **`off` is accepted** because `run_ahead` accepts it. Neither reader
  accepts `false` or `no`, so this one doesn't either.
- **Deterministic mode:** whether a defer happens depends on whether the
  host GPU has finished a query, which is wall-clock time. With the keys
  on, the order in which reports and semaphores are written would then
  vary from run to run. They stay off unless asked for, the rule
  `run_ahead` already follows. The reader takes the `deterministic` key,
  not `xbox_GuestDetOn`, for the reason `run_ahead_init` gives: the mode
  is decided at the first guest join, after the first read.

## Game opt-outs

A game turns a key off with `D(OCC_SEMA_DEFER, "0")` in
`RECOMP_ENV_GAME_DEFAULTS`. It guards that line with
`#ifdef RECOMP_ENV_HAVE_OCC_DEFER_DEFAULT`, because a public toolkit pin
older than this change has no such rows. Auto Modellista uses this for
`occ_sema_defer` until the tracker item rules on its race crash.
