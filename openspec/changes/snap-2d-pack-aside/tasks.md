## 1. Toolkit (branch feat/snap-2d-pack-aside off posix-host/portability 5a4a82d8, tip ab581df4)

- [x] 1.1 `nv2a_snap_pack_aside(pack_scale)` in `nv2a_backend_common.h`; `nv2a_ps_consts_snap`'s `rt_mask` renamed `keep`.
- [x] 1.2 D3D11 `setup_pixel` and Metal `metal_on_draw`: a stage with a pack scale above 1 joins the keep mask.
- [x] 1.3 ctest (`tests/render_scale`): the helper over scales 0-4, `nv2a_stage_pack_scale` cases that stay snapped, a keep mask from entry widths, a kept stage holding its fill `.z`, a stock stage still snapping in 2D only.
- [x] 1.4 `docs/runtime/config.md` (`render.snap_2d`), menu help for "2D on guest grid".

## 2. cat (branch spec/snap-2d-pack-aside off main 41ed369c)

- [x] 2.1 This change; `docs/env.md` `RECOMP_RENDER_SNAP_2D` row.

## 3. Gates

- [x] 3.1 Mac build, `tests/posix_ctest.sh`: 164 pass, 0 FAIL (render_scale pass).
- [x] 3.2 PC native D3D11 BLiNX 2 golden: attract, stage1, story pass (exe 79056398474f).
- [x] 3.3 LOAD GAME at RS3, snap on, with the pack, before and after (crops): after matches snap off.
- [x] 3.4 stage1-2 flips/s, pack on, snap on: before 41.4/41.5, after 43.8/44.2 (no drop).
- [x] 3.5 build-all Windows on the PC (toolkit ab581df4): blinx2, blinx1 pass.
- [ ] 3.6 Metal golden and the Mac build-all leg at the next release round.
