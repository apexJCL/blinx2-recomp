## 1. Toolkit (branch feat/pack-text-mips off posix-host/portability)

- [x] 1.1 Pack v6: `XRTP_FLAG_MIP_BLEND` read, counted, logged; refused under v5.
- [x] 1.2 `nv2a_stage_lod` blend and bias; `nv2a_stage_blend_bias`; key bit 49.
- [x] 1.3 D3D11 `MipLODBias`, Metal `tex_bias`; `RECOMP_DEBUG=pack_mip_bias`.
- [x] 1.4 ctests: `render_scale` (blend cases, bias parse) and `tex_pack` (v6).
- [x] 1.5 Docs: texture-pack.md v6, config.md, reset-statics.md.

## 2. CLI (branch feat/pack-text-mips off main)

- [x] 2.1 `mips = "guest"` in `chain_levels`, `mips.chain`, the config check, the preview.
- [x] 2.2 `FLAG_MIP_BLEND`, `VERSION_BLEND` = 6, written only when marked; the record and manifest.
- [x] 2.3 Tests and docs/texture-pack.md.

## 3. cat (branch feat/pack-text-mips off main)

- [x] 3.1 This change; `[class.font|ui|text] mips = "guest"`; `docs/env.md` row.

## 4. Gates

- [x] 4.1 Mac build, `tests/posix_ctest.sh` 0 FAIL; CLI pytest (3225 pass; only the known
      `test_config_defaults` `render.ao` drift fails) and ruff; cat pytest and ruff.
- [x] 4.2 PC native D3D11 BLiNX 2 goldens, no pack: attract, stage1, story all pass
      (2026-11-08, cat 760624c4, toolkit 7ce0cdb4, CLI b40544b).
- [x] 4.3 PC crops at RS2 and RS3 (2026-11-08, PC D3D11, ui-preset packs of 321 entries:
      none, `full` = nearest level, `guest` = blend at biases -0.5, -0.25, 0):
      LOAD GAME names and footer, CONFIRM/CANCEL art, stage1-2 Time counter and life
      gauge, radar, item bar and cursor, objectives, dialog. Verdicts:
      - none: stair-stepped strokes and doubled stems at RS2, fringe dots on the Time
        counter at RS3, a stepped radar beam edge.
      - nearest: softer, and faint ghost marks between the font's glyphs at RS2 (the
        lower level's neighbours).
      - blend 0: the same ghost marks at RS2 (LOD 1.3 weighs level 2), soft at RS3.
      - blend -0.25: clean, slightly softer than -0.5.
      - blend -0.5 (the default): clean at both scales, no ghosts, smooth stems.
      The speck stays gone in every blend arm. The CONFIRM/CANCEL art and the
      dialog barely change. Default bias kept at -0.5.
- [ ] 4.4 Metal golden and the Mac build-all leg at the next release round, plus one
      Metal LOAD GAME crop at RS2 with the v6 pack: the blend there (shader `tex_bias`,
      `nv2a_pb_metal.m` 3525-3531, the `exp2(tex_bias)` gradients) is not yet seen on
      screen.
