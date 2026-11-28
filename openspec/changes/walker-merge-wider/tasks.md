Conventions: toolkit branch `ITEM/merge-batches` off `posix-host/portability`
(4a9a117b); cat branch `ITEM/merge-batches` off `main` (812ab2a9).

## 1. Instrument

- [x] 1.1 Method log of BLiNX 2 @stage1 flip 2100 classified
      (`notes/ITEM/mlog_merge.py`): cull face is the top breaker.
- [x] 1.2 `pb_merge_why` counter and `[PB-MERGE]` line.

## 2. Rule (toolkit)

- [x] 2.1 `nv2a_merge_add` flip flag; the chain keeps its first faces.
- [x] 2.2 `merge_continues`: face changes and redundant cull enable /
      vertex array writes between batches; `merge_take` parity.
- [x] 2.3 `merge_flush` draws with the chain's faces and restores.
- [x] 2.4 `pb_merge=narrow`; `recomp_env.h` rows; `docs/env.md` rows.

## 3. Tests and gates

- [x] 3.1 `tests/pb_draw_merge`: face flip, front face, FRONT_AND_BACK,
      redundant and changed writes, a method inside a batch, narrow.
- [x] 3.2 POSIX ctests 0 FAIL; Mac build.
- [x] 3.3 Numbers: Mac Metal and the Linux/Proton host D3D11, narrow against wide.
- [x] 3.4 BLiNX 2 D3D11 golden on the Linux/Proton host Proton (attract, stage1,
      story); Metal golden.
