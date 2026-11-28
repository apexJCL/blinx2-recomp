# Hex-tile sampling for organic tiles

## Why

The tiling spike found that an upscaled ground texture shows
its repeat more than the original did: the sharper rock, sand and grass
tiles turn into a visible grid over a large floor. The repeat-span trace
 now says which world textures one draw repeats (`uv_span_u`
and `uv_span_v` over 1.25, `xbr enhance textures inventory --tiles`).
Stochastic hex tiling (Heitz and Neyret 2018, in the simplified form of
Mikkelsen 2022) breaks the repeat without new art. Each pixel blends
three copies of the texture, each one moved by a random offset that is
fixed per cell of a hexagonal grid. It suits organic surfaces only.
Bricks, planks and other straight-line patterns break up along the hex
seams, so they are never marked.

## What changes

- **Pack format (XRTP v4):** entry flag bit 6, `XRTP_FLAG_DETILE_HEX`
  (0x40), on world entries only. The CLI writes v4 only when an entry
  carries the mark, so a stock pack keeps its v3 bytes. The toolkit
  reads v1 to v4.
- **CLI (`xbr enhance textures build`):** a rule row may say
  `detile = "hex"`. The build applies it only to an entry that meets
  all of these:
  - world class;
  - wrap on both axes;
  - traced as a tile, with a span over 1.25 on both axes;
  - not straight-lined (the brick and plank guard).

  `--list` shows `detile=hex`, or why the mark was refused, and the
  manifest records it.
- **Toolkit option `textures.detile`** (`RECOMP_TEXTURES_DETILE`,
  enhancements layer):
  - `off` (default) or `on`;
  - live from the in-game menu (Pack section);
  - named in the pack log line only when it is on.
- **Toolkit shaders (D3D11 HLSL and Metal MSL, mirrored):**
  - a helper `nv2a_hex` next to `mag_span`: three `SampleGrad` fetches,
    about 30 ALU;
  - the plain 2D sample of a combiner shader, only in the variant built
    for draws that bind a marked entry, branches on a per-stage flag.
    The flag sits in its own small constant buffer: D3D11 `b4`, Metal
    `buffer(3)`;
  - every other shader keeps its stock text.

Not in scope:

- the basic (non-combiner) shader `fs_basic`, the CPU rasteriser, and
  rotation of the copies (baked lighting would rotate with them);
- choosing per draw by the measured span. The CPU does not know a
  draw's span, so the mark applies to every draw of a marked texture,
  and the trace confirms where that is.
- The Deck cost check is a later task.

## Stock is unchanged

- **Option off:**
  - no key bit is set, so every shader text is byte-identical to today's
    (split ctests);
  - no buffer is bound;
  - the frame is identical; the goldens pass unchanged on D3D11 and
    Metal.
- **Option on but no marked entry bound:** the same holds, since only a
  draw that binds a marked entry selects the variant.
