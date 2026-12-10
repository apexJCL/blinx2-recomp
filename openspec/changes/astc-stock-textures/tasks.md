# Tasks

- [x] Coordinate the format with the texture-packs session (v7 flag 0x200,
      separate slot under pack/edits)
- [x] Toolkit: XRTP v7 reader (`nv2a_tex_pack.c`), the stock slot
      (`nv2a_tex_pack_load_stock`, `_find_stock`, counts),
      `nv2a_stage_stock_find`, D3D11/Metal refuse ASTC entries
- [x] Toolkit: GLES `astc` cap, `tex_stock` upload, 300-flip stock line
- [x] Toolkit: `textures.stock` key (`enhance_cfg.c`, `enhance.c`),
      `RECOMP_TEXTURES_STOCK` row in `recomp_env.h`, `nv2a_stats` fields
- [x] Toolkit ctests: tex_pack (`test_v7`, `test_stock`), tex_dump
      (`test_stock_find`)
- [x] Toolkit docs: texture-pack.md (version table, v7, "Stock transcode
      cache"), config.md, reset-statics.md
- [x] CLI: pack v7 (`pack.py`), `enhance textures stock` (`stock.py`),
      astcenc pin, golden guard, manifest key, layout refusal, tests
- [x] cat: docs/env.md row
- [x] CLI docs: docs/texture-pack.md section, CHANGELOG
- [ ] Gates: toolkit Mac build + posix ctests, CLI pytest + ruff,
      audit-public.sh, cat pytest + ruff
- [x] Build BLiNX 1's APK with the branch (PC), measure on the phone:
      GPU ms a flip in rd12's opening view at 2x/aniso 16 and 1x, stage-start
      upload (px_stages), before/after (design D6); 6x6 skipped (orchestrator,
      no sampling cost to save), default 4x4 for both footprints
- [ ] Merge note (notes/astc-packs/merge-note.md)

Review fixes (review of toolkit 94c2aedf, CLI 1192142):
- [x] A stock entry with fewer levels than the guest binds is passed over
      and decoded (`nv2a_tex_pack_find_stock` takes the guest's count;
      `_stock_short`, "short chains decoded" in the GLES line); ctests in
      tex_pack and tex_dump (toolkit 4f409160)
- [x] The cache is `textures.stock.xrtp`, never `*.pack` (the menu's Pack
      page lists those as HD packs); layout.py refuses the name, `--out`
      refuses `*.pack`; tests (CLI 1802dcc)
