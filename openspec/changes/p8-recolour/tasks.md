## Context

The tracker item (toolkit). Branch `feat/p8-recolour` off `posix-host/portability`
in `wt/palette-pack/xboxrecomp`; spec on `spec/p8-recolour` in
`wt/palette-pack/cat`. Heavy runs on the PC (`D:/bench/scratch/palette-pack-bench`),
under `D:\bench\.bench-lock`. The tracker item (CLI) follows from design D5 and D6.

## 1. Toolkit

- [x] 1.1 `nv2a_stage_plane_hash`, `nv2a_stage_palette_hash`; `nv2a_stage_hash` built from them (D1).
- [x] 1.2 Pack v5: `XRTP_FLAG_RECOLOUR`, refused with BC flags, recolour count, `find_recolour`, `recolour`, `recolour_texels`, release keeps the payload (D3, D4, D5).
- [x] 1.3 `nv2a_stage_pack_find` and `nv2a_stage_pack_texels` in `nv2a_backend_common`; D3D11 and Metal 2D uploads use them (D2, D8).
- [x] 1.4 Dump sidecar `plane_hash` and `palette_argb` for P8 (`nv2a_stage_dump_upload`), and `<plane_hash>.xti` with the guest's index bytes once per plane (D6).
- [x] 1.5 Log line and menu info (D7).
- [x] 1.6 Docs: `docs/formats/texture-pack.md` (v5, recolour section, test vector), `docs/formats/texture-dump.md`.

## 2. Tests

- [x] 2.1 `tests/tex_pack`: test vector, v5 load, find and find_recolour kept apart, aspect, release keeps the payload, BC1 + recolour refused, v4 has no recolour entries, v6 refused.
- [x] 2.2 `tests/tex_dump`: hash split identity, sidecar keys (P8 only), exact entry wins, recolour for an unseen palette equals the guest decode, kind and pack switches.
- [x] 2.3 `tests/posix_ctest.sh`: 0 FAIL on the Mac.

## 3. Gates

- [x] 3.1 BLiNX 2 native D3D11 golden on the PC (`blinx2 bench golden`, `BENCH_BUILD_HOST=bench host-win`): attract, stage1, story pass on 15b3e936 and a96a1ea2.
- [x] 3.2 Pack-on check on the PC: a hand-made v5 pack of 4 recolour entries (Blinx's eye, glass, glove, jacket planes; 3 to 8 live palettes each) hits 46 times in the story hub; the recoloured goggles and gloves follow each live palette (crops on the tracker only). The `.xti` run wrote 27 planes, each `XRTI` with 64 + extent bytes.
- [x] 3.3 stage1 flips/s, 105 s at scale 1: pack off 33.6, pack on 33.6.
- [x] 3.4 `notes/build-all.sh` with `TOOLKIT=` and `WIN_BUILD_HOST=bench host-win TARGETS=windows`: BLiNX 2 and BLiNX 1 pass on a96a1ea2; Mac leg skipped for disk.
- [ ] 3.5 Metal golden: deferred to the next release round.

## 5. Review fixes (review of a96a1ea2)

- [x] 5.1 Volatile palettes: per-entry ring of 16 recent palettes on a flip clock; more than 12 new in 30 flips falls back to the guest texels with a generation bump; back after 60 quiet flips (D3). Blend in two lanes without a division (D3).
- [x] 5.2 Recolour buffer counted in the resident bytes, freed at release past 8 MiB (D4).
- [x] 5.3 D6: a reused dump directory can lack an `.xti` for a plane already at `NV2A_TEX_DUMP_VOLATILE`; the tracker item handles missing `.xti` files.
- [x] 5.4 Recolour misses tagged kind off, pack off, volatile or refused (D7).
- [x] 5.5 Tests: volatile burst, quiet return, slow palettes, bump grace, buffer accounting, exhaustive blend, v4 with bit 7 refused, RECOLOUR|DETILE_HEX, a swizzled 16x8 plane with 3 mips through `nv2a_stage_pack_find`.
- [x] 5.6 `tests/posix_ctest.sh`: 0 FAIL on the Mac (164 pass, 4 skip, 18 n/a) on cfcccfa8.
- [x] 5.7 On cfcccfa8 on the PC: D3D11 golden attract, stage1 and story pass; story hub with the v5 pack still has 46 hits, no plane turns volatile, and the frame at flip 2000 (scale 3) matches the a96a1ea2 one bit for bit; stage1 105 s at scale 1 with the pack on runs 33.6 flips/s, as before.

## 6. Second review (a96a1ea2..a7b84fe9)

- [x] 6.1 Count every upload under a palette other than the entry's last one, not only palettes missing from a ring, so short cycles turn volatile and stay so while they play (D3).
- [x] 6.2 Bump cost recorded in D3; each return of a plane doubles its quiet time, up to 1920 flips.
- [x] 6.3 Release also on a refused recoloured upload (D3D11 `tex_alloc`, Metal `tex_make`) (D4).
- [x] 6.4 Tests: 8-step and 16-step cycles past the quiet window, the doubling and its cap, editor picks every 10 flips stay recoloured; `tests/posix_ctest.sh` 0 FAIL (164 pass, 4 skip, 18 n/a) on a4686869.
- [x] 6.5 On a4686869 on the PC: D3D11 golden attract, stage1 and story pass; the v5 hub pack still hits 46 times, no plane turns volatile, and the scale-3 frame at flip 2000 is bit-identical to the a96a1ea2 one.

## 4. CLI

- [ ] 4.1 Inventory keys P8 by plane: dump `plane_hash` and `.xti` first, game-file planes only as an optional extra source (no build-time pairing needed).
- [ ] 4.2 Build writes recolour entries (pair and weight decomposition per level), v5 only when present, test vector in the tests.
- [ ] 4.3 In-file palette pairing (Burnout 3 car paints) as exact entries.
- [ ] 4.4 Docs.
