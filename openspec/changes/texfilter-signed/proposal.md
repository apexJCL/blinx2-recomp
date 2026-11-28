# NV2A TEXFILTER signed channels

## Why

`NV_PGRAPH_TEXFILTER0_{A,R,G,B}SIGNED` (bits 28-31 of each stage's
SET_TEXTURE_FILTER) mark texel channels whose bytes are two's complement.
Neither GPU backend read them, so a signed texture was sampled as unsigned
bytes. BLiNX 2's first-level water (apexJCL/blinx2-recomp#8; the same bug in
ngbrecomp#16) draws with one such stage: stage 0 is a G8B8 du/dv map
(format 0x28, filter E2063ECE: R, G and B signed, trilinear), read by two
BUMPENVMAP stages. The bump decode already takes the byte as signed (toolkit
6385aaf8), so the visible error is the filter: where du/dv crosses zero the
sampler averages 0xFF (-1) and 0x01 (+1) to 0x80 (-128), and the water
shows blocky offset patches and streaks.

## What changes

- **Toolkit, shared code:** `nv2a_tex_filter_signed` decodes the mask (1 A,
  2 R, 4 G, 8 B); `nv2a_ps_signed_key` packs it per stage for the stages
  whose mode reads a texture; `nv2a_tex_signed_bias` flips each marked
  byte's top bit before upload.
- **Both backends (D3D11, Metal):** a combiner draw's signed stage uploads
  its guest texels biased (offset binary), so the unsigned filter
  interpolates the signed value; the texture cache keys the signed mask,
  so the same texels bound unsigned are another entry. The shader key
  carries the mask and which signed stages are not biased (a render target
  or a pack entry). Shader: biased `x = 2u - 256/255`, exact under
  filtering; unbiased `x = 2u - (u >= 127.5/255) * 512/255`, exact for point
  sampling. Bump and dot stages read the stock bytes back (`xr`), so their
  decode is unchanged.
- **Stock:** a draw with no signed bits has the same key, the same shader
  text and the same texels as before.

## Impact

Toolkit only (`d3d8_combiners_*`, `nv2a_backend_common.h`,
`nv2a_pb_d3d11.c`, `nv2a_pb_metal.m`), plus the ctest `nv2a_tex_signed`.
No game code. Every game that sets the bits gets the fix.
