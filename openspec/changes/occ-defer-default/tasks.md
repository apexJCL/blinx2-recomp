# Tasks

- [x] Toolkit: `nv2a_occ_defer_on` (unset or empty on, `0`/`off` off, unset off in the
  deterministic mode); both key reads use it; recomp_env.h help text
- [x] gr_notify cases: unset, empty, unset deterministic, `=0`, `=off`, `=1`
- [x] `RECOMP_ENV_HAVE_OCC_DEFER_DEFAULT` for game-level opt-outs
- [x] Auto Modellista: `D(OCC_SEMA_DEFER, "0")` and its docs/env.md row
- [x] cat docs/env.md rows
- [x] Gates: posix ctests, Mac build
- [x] BLiNX 2 Metal golden on the default (toolkit 0dd60f5f): attract,
  stage1, story pass; stage1 queued 5,114 releases over 1,879 of 2,648
  flips
- [x] BLiNX 1 on Metal (it has no golden.json): the stage 1-3 pad
  record from a fresh hdd runs all 1,892 flips to pad_quit with the
  default and with both keys `=0`. Stage flips 1066-1892, default vs `=0`:
  walk 7.02 vs 8.79 ms, settle 1.25 vs 3.40 ms, wall 33.8 vs 33.5 ms
  (30 fps both); 33,823 deferred checkpoints and 6,849 queued releases
  with the default, none with `=0`
- [x] BLiNX 2 D3D11 golden on the Linux/Proton host (GE-Proton11-7, toolkit b39fbdc0, exe 193903fbcf76): attract, stage1, story pass (bench-logs 20261113-084155, -084315, -084506)
