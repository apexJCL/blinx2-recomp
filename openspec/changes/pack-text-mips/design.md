## Context

The spike found that all of BLiNX 2's text and HUD textures are
flat 2D batches. The guest filter is linear_mip_linear, but there are no
guest mips. The tracker item moved `render.snap_2d` aside for pack stages, so they
sample with plain `Sample` and the sampler's bias. The spike's probe
(toolkit 0a894111, D3D11 only) built a box chain at upload and showed that
the aliasing goes away.

## Options

1. **A runtime chain** (toolkit). It builds the chain at upload from level
   0, on both backends.
   - It needs a C copy of the CLI's alpha-weighted `mips.down2`, on D3D11
     and on Metal.
   - Every upload of a one-level pack entry pays for it.
   - It cannot tell text from a world texture without a mark, so it needs
     the same pack flag as option 2 anyway.
2. **A chain built with the pack** (CLI, stdlib only). The CLI already
   builds alpha-weighted chains (`mips.chain`), and the pack format holds
   chains since v3.
   - The runtime only has to sample the chain well.
   - The chain's levels are fixed at build time, so they can be made to
     keep the font's slot edges on their grid.
3. **A different mip filter** for every forced chain. This would change
   the world packs that ship chains today. It goes against the rule that a
   feature is opt-in.

**Chosen: 2, plus a pack-driven filter change.** The chains come from the
CLI. The mark that changes the filter travels with the entry, so only a pack
built with `mips = "guest"` behaves differently.

## Evidence (offline sim)

The sim (numpy, the tracker item scratch) composites the 4x font atlas row (PT Sans
Narrow, `font_gap` 0.5) and the 3x `b2_gamen_life01` over green. It samples
the way the GPU does, and scores RMSE against an 8x8 box-supersampled
reference. `s` is screen pixels per guest texel.

| Font, s | none | nearest level (today's forced chain) | linear | linear, bias -0.25 | linear, bias -0.5 |
|---|---|---|---|---|---|
| 1.0 (RS1) | 15.19 | 9.86 | - | - | 5.24 |
| 1.62 (RS2) | 9.54 | 5.40 | 7.30 | 5.48 | **4.34** |
| 2.43 (RS3) | 5.58 | 7.71 | 4.75 | **2.97** | 3.59 |

- The nearest level is worst at RS3: LOD 0.72 rounds to the 2x level.
- Plain linear is too soft at RS2.
- Summed over the scales, bias -0.5 scores 43.3 and bias -0.25 scores 48.9.
- On the art, -0.25 (9.5) and -0.5 (11.2) are close, and both beat nearest
  and plain linear.
- -0.5 is the default. `pack_mip_bias` lets the PC runs confirm it on the
  real frames.

## Decisions

- **D1, chain length.** `guest` gives `1 + ceil(log2(scale))` levels, plus
  the guest's own levels after the first, capped at the full chain. The
  runtime's forced range is `[0, log2(scale)]`, so a 3x chain's third level
  (0.75x) is reached only partly. A 2x chain stops at the guest's size.
- **D2, the mark.** `FLAG_MIP_BLEND` is bit 8, pack v6. The CLI sets it on
  entries with `mips == "guest"` and more than one level, and only where the
  entry is an exact multiple of the guest up to 15 (the runtime's
  `nv2a_stage_pack_scale`; off that, the runtime samples scale 1 and forces
  no chain, so the CLI builds one level). Its effect is
  limited to the forced-chain case: a guest that mips, and an entry of one
  level, sample as before.
- **D3, the bias.** -0.5 (`NV2A_STAGE_BLEND_BIAS`), one value per process,
  so key bit 49 alone tells the blend states apart. D3D11 puts it in
  `MipLODBias` when the guest has no chain of its own. Metal puts it in
  `mpc.tex_bias[k]`, which `sample()` applies. A guest with its own chain
  keeps its own bias.
- **D4, font guard.** The 4x levels are 4x, 2x and 1x: every slot edge, a
  whole stock texel, stays on each level's texel grid. A bilinear tap at the
  quad edge still reaches half a texel of the level sampled. That is at most
  0.5 stock texel at level 2, which is what `font_gap = 0.5` covers.
- **D5, defaults.** The CLI's class defaults stay `mips = "none"`. Only
  BLiNX 2's config asks for `guest`.
- **Out of scope.** `enhance hud --import` and `--from-dumps` keep their own
  `--mips auto|full|none` and never build a `guest` chain or the mark.

## Risks

- A text entry drawn magnified is unaffected, because the mip only matters
  when the texture is minified.
- A game that draws a marked entry at more than its guest size, with a
  negative LOD, samples level 0 as before.
- The CPU rasteriser ignores the mark. That gap is recorded in TASKS.
