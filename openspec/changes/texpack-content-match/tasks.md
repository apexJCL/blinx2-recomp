# Tasks

Toolkit (`feat/ITEM-level0-key` off `posix-host/portability`; prototype
be1691c8 on `spike/ITEM-content-match`):
- [x] `nv2a_stage_pack_find`: level-0 fallback (D1, D2), `nv2a_stage_top_hash`,
      level-0 hit count, `tex_pack_exact` debug row, `reset-statics.md` rows
- [x] `nv2a_stats`, the 600-flip trace line (Metal, D3D11) and the enhance
      menu's Pack page: level-0 hits beside hits
- [x] tex_dump: `top_hash` in the sidecar of a mipped swizzled or DXT upload
- [x] ctest: `test_top` with the sidecar cases; menu, overlay and text stubs
- [x] Docs: texture-pack.md (Level-0 key, lookup order), texture-dump.md,
      runtime/config.md
- [x] Gates: Mac build, targeted POSIX ctests, Windows cross-build
- [ ] Covered by the round sweep, not this merge (merge-gates round
      sweeps, 2026-12-02): the BLiNX 1 and BLiNX 2 Metal and D3D11 goldens
      without a pack (stock unchanged), and the Proton run of the renderer
      path
- [x] Review fixes: an exact entry of a class off stays stock
      (`nv2a_tex_pack_holds`, ctest `test_exact_wins`); skipped keys dropped
      (`[[dropped_top]]`); exact decoded joins with the runtime's widening;
      the longer chain kept for a shared key

CLI (`feat/ITEM-level0-key` off main 0587eb8):
- [x] inventory: `top` per candidate; joins by `top_hash`, then by decoded
      level 0 (`by: top`) (D6)
- [x] pack: file entries keyed by `top`, dump-only entries by their hash;
      `key_by_top`, `shared_top` in the record (D4, D5); `hash:` rules
      match `top`
- [x] tests and docs (texture-pack.md, manifest.md, CHANGELOG)

Game repos:
- [x] BLiNX 1: name rules replace the 37 `hash:` rules
      (`feat/ITEM-name-rules`); split pack rebuilt from the files plus
      three early dumps and compared in game on rd21, rd51, rd81
- [x] BLiNX 2 and AM: classified (D10); key-equivalent packs from the files
      compared in game against the dump-built picks
- [x] cat: `tex_pack_exact` row in `docs/env.md`
- [ ] BLiNX 2: drop the `hash:` rules that name rules now reach (306 in
      `texpack/blinx2-split`), after that branch merges
