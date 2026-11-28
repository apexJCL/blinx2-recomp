## Why

The texture pack ships BLiNX 2's font at 4x, its HUD art at 3x and its text at
2x, each as one level. The game draws them minified:

- the font at about 0.81 to 0.835 of its 4x entry at render scale 2 (LOAD
  GAME save names);
- HUD art at 0.5 (Time counter, life gauge);
- the cursor at 0.75 and the radar at about 0.79.

With one level, `nv2a_stage_lod` gives the stage no mips, so these draws
alias: stems double or drop at RS2, and RS3 shimmers.
A chain alone is not enough either. Under a guest of one level the sampler
forces the nearest level over `[0, log2(scale)]`, and that snaps the font
at RS3 (LOD 0.72) to the 2x level, which is too soft. At RS2 it minifies
the 2x level 1.23 times.

## What Changes

CLI, game-agnostic:

- **`mips = "guest"`** for a class or rule builds the chain down to the
  guest's size, then the guest's own levels below it. That is 3 levels at 4x
  and 3x, 2 at 2x. Each level is the entry at half the scale of the one
  above.
- Entries built with it get **`FLAG_MIP_BLEND`** (0x100). The pack is
  written as **version 6** only when an entry carries the mark, so every
  other pack keeps its bytes and version.
- The record and manifest say `mip_blend = true`. Docs:
  `docs/texture-pack.md`.

Toolkit, game-agnostic:

- The reader takes v6 and bit 8 (`XRTP_FLAG_MIP_BLEND`), and counts and logs
  the marked entries.
- `nv2a_stage_lod` gains `blend` and `blend_bias`. A forced chain under a
  marked entry samples linear between levels (mip 2) with an LOD bias of
  -0.5. Key bit 49 marks it.
- D3D11 sets the bias in `MipLODBias`. Metal has no sampler bias, so it sets
  the stage's `tex_bias` shader constant instead.
- Debug knob `RECOMP_DEBUG=pack_mip_bias=x` (-2 to 2) for A/B.
- ctests in `render_scale` and `tex_pack`. Docs: `docs/formats/texture-pack.md`
  (v6), `docs/runtime/config.md`, `docs/reset-statics.md`.

cat:

- `config/enhance-textures.toml`: `[class.font]`, `[class.ui]` and
  `[class.text]` set `mips = "guest"`.
- `docs/env.md`: the `pack_mip_bias` row.

## Impact

- With no pack, or a pack without the mark, nothing changes. The flag
  appears only when a config asks for `guest`, and the blend path sets key
  bit 49 only under the mark. The no-pack goldens on D3D11 confirm this.
- A pack with the mark needs a toolkit that reads v6. An older runtime
  refuses the pack whole and plays stock, as with v4 and v5.
- Size: the chain adds a third for 4x and 3x entries and a quarter for 2x.
  The text, font and HUD set is a few MB.
- The `font_gap` reasoning holds as written in `game.toml`. The
  levels are 4x, 2x and 1x, so their texel grids keep the stock slot edges.
  RS2 and RS3 blend levels 0 and 1, and RS1 blends levels 1 and 2.
