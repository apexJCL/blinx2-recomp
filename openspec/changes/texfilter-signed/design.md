# Design

## Semantics

The hardware reads a signed byte b as v = 2 s / 255 with s = b < 128 ? b :
b - 256. xemu was read as reference only (GPL); no code from it.

Source: nxdk_pgraph_tests (abaire), suite "Texture signed component tests"
(`src/tests/texture_signed_component_tests.cpp`), test
`txt_A8R8G8B8_ADD`, golden image
`nxdk_pgraph_tests_golden_results/results/Texture_signed_component_tests/txt_A8R8G8B8_ADD.png`
(640x480). The test draws a 0..255 ramp in one channel through a combiner
that passes the texel with MAP_UNSIGNED_IDENTITY, once with the channel
unsigned and once signed. Measured on the first section's signed row
(alpha 0xFF, x from the left edge 64): b 0x01 reads 2, 0x20 64, 0x40 128,
0x64 200, 0x7F 254, and every b from 0x80 reads 0. So the positive half is
2 b / 255, measured.

Open question: the negative half is clamped to 0 by the unsigned identity
map in that test, so its magnitudes are not measured there. Two's
complement (0x80 -256/255, 0xFF -2/255) is the assumption, symmetric with
the positive half and with the bump decode's own s/128 reading of the same
bytes (toolkit 6385aaf8, the Bump_map goldens). The SADD and SREVSUB
images of the same suite, or a combiner with SIGNED_IDENTITY, would settle
it; not done here.

## Why bias at upload, not only remap after the fetch

A remap after the fetch is exact for a point-sampled texel only. Filtering
happens first, in the unsigned domain, so neighbours across zero (0xFF and
0x01) blend to 0x80 and read -128. The water's signed stage is only a bump
source, whose decode already takes the byte as signed, so a post-fetch
remap alone changes nothing there. XOR 0x80 per signed byte makes the
stored value u' = (s + 128) / 255, linear in s, so the filter gives the
filtered signed value: s = 255 u' - 128, v = 2 u' - 256/255.

Guest textures are always CPU-decoded to A8R8G8B8, so the bias is one XOR
pass over the decoded levels (cubes too). Render targets bound as textures
and pack entries are not decoded by us: they stay stock bytes and take the
point-exact remap.

## Keys

- Texture cache: `sgn` (the mask the stage was bound with) in the match. A
  draw with fs_basic (no combiners) binds with 0, so it never sees biased
  texels.
- Shader key `key[36]`: bits 8-23 the signed nibbles, bits 24-27 the signed
  stages bound unbiased. The combiner state gets `tex_signed[n]`, with
  `NV2A_TEX_SIGNED_BIASED` (0x10) for a biased stage.
- Metal picks the shader before binding: the first pick assumes every
  signed stage biased and the detile re-pick runs again when one was not
  (`s_fs_sraw`). D3D11 binds first, so its key is right the first time.

## Bump and dot inputs

`xr<8+i>` holds the stage's texel as the stock bytes: a copy for the
unbiased case, and `u' + 128/255 - step(127.5/255, u') * 256/255` for the
biased one (the filtered signed value in two's complement, which the bump
decode's round and wrap take as before).

## Gaps

- CPU rasteriser: ignores the signed bits (it only has to build).
- A border colour on a biased stage is not biased.
- A channel the texel does not carry, marked signed, reads a constant
  through the remap: the biased path reads 1.0 as 2 - 256/255 = 254/255
  (about 0.996), the unbiased path reads it as 0xFF, -2/255. Both sources
  of such a constant do this: an X8R8G8B8 render target bound as a
  texture, whose alpha `alpha_only` forces to 1, and guest textures whose
  format has no such channel (the decoder fills 0xFF, which the bias makes
  0x7F). What the hardware returns there is not measured.
- Metal: a signed stage bound unbiased whose variant does not compile
  draws with fs_basic and its stages bound again unbiased (as D3D11's
  stages_flat); a hex variant that fails retries the stock text with the
  same remap first. With no stage unbiased the first pick, which assumed
  every signed stage biased, is right and is kept.
