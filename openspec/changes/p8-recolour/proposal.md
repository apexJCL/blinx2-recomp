# Change: Palette-independent P8 pack entries (XRTP v5 recolour)

## Why

A texture pack swaps a guest texture by hash, and a P8 texture's hash folds
its palette in (`nv2a_stage_hash`): a new palette is a new texture. BLiNX 2's
character editor builds each part's palette from the player's colours, so the
`z_p2_*` player parts (199 index planes, about 7.7% of texture draws) get a new
hash for every character. The spike found up to 11 palettes per
plane in four dumps, only 26 of 164 P8 textures on the file's palette, and
custom colours that no dump can ever cover. An exact (plane, palette) entry
per dump does not scale, and a colour lookup table over the upscaled image
fails (10 to 17 dB on jackets, two zones under one grey palette).

The spike's index-aware recolour scored 26 to 34 dB against upscaling each
live-palette image directly. It upscales the plane once, stores two palette
indices and a weight per output texel, and mixes the bound palette's two
colours at upload. Every palette of the plane, including ones nobody dumped,
gets an upscaled texture.

## What changes

- **Toolkit** (`posix-host/portability`, shared layer, no per-game code):
  - `nv2a_stage_hash` is split into `nv2a_stage_plane_hash` (index bytes) and
    `nv2a_stage_palette_hash`. The full hash is unchanged bit for bit.
  - Pack format **v5**: entry flag `XRTP_FLAG_RECOLOUR` (bit 7), keyed by the
    plane hash, with a payload of (i0, i1, w) per texel. v1 to v4 read as
    today.
  - Lookup (`nv2a_stage_pack_find`): the exact full-hash entry first, then,
    for a P8 2D stage and only when the pack holds recolour entries, the
    plane's recolour entry.
  - The CPU recolour (`nv2a_tex_pack_recolour`) runs in the kernel library,
    so D3D11 and Metal share it. The CPU rasteriser does not read packs.
  - The texture dump sidecar of a P8 upload gains `plane_hash` and
    `palette_argb`.
  - The load log and the in-game menu's info page show the recolour count.
- **CLI** (after this change): inventory keyed by plane, recolour
  entries written from the plane's upscale, in-file palette pairing (Burnout 3
  car paints). Design D5 and D6 hold the contract it builds on.

## Non-goals

- A GPU recolour (a shader palette lookup). The CPU pass runs when a
  (plane, palette) goes up, and the result then sits in the texture cache
  like any texture. A plane whose palette keeps changing is not recoloured
  (design D3, volatile palettes).
- Cube-map P8 textures: no pack entry is a cube.
- BC payloads for recolour entries: blocks would blend indices.

## Impact

- No pack, or a pack without recolour entries: the upload path and every
  hash are unchanged, and no plane hash is computed. Stock behaviour and the
  goldens do not move.
- A v5 pack needs a runtime that reads v5, since older runtimes refuse it
  whole. The CLI writes v5 only for a pack that holds a recolour entry.
