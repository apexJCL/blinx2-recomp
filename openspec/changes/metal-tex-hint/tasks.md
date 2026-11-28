Conventions: toolkit branch `ITEM/metal-stages` off `posix-host/portability`
(ec099d41); cat branch `ITEM/metal-stages` off `main` (d194bbd4).

## 1. Measure

- [x] 1.1 Baseline `pb_cost` run, BLiNX 2 @stage1, Metal, flips 2000-2280.

## 2. Change (toolkit)

- [x] 2.1 `nv2a_tex_cache_slot` in `nv2a_backend_common.h`; D3D11 uses it.
- [x] 2.2 Metal `tex_bind_body`: hint check before the scan, hint write.

## 3. Tests and gates

- [x] 3.1 `tests/nv2a_tex`: slot range, hint against scan.
- [x] 3.2 POSIX ctests 0 FAIL; Mac build (macOS and Windows cross).
- [x] 3.3 After run; numbers in `TASKS.md`.
- [x] 3.4 BLiNX 2 Metal goldens (attract, stage1, story).
