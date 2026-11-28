# Design

## D1. The sampling (Mikkelsen 2022, offsets only)

`t` is the normalised coordinate the stage samples (`uv * tex_scale.xy`).
The shader:

1. Puts `t` on a triangle grid: `s = t * 2√3`, then
   `k = (s.x - s.y / √3, s.y * 2 / √3)`.
   - The cell's corner is `floor(k)`; the fractions are `f = fract(k)`
     and `z = 1 - f.x - f.y`.
   - The weights are `(−z, 1 − f.y, 1 − f.x)` in the upper triangle
     (`z < 0`) and `(z, f.y, f.x)` in the lower one.
   - The three vertices are the matching corners.
2. Fetches the texture three times at `t + offset(vertex)`. Each fetch
   uses `SampleGrad` with `t`'s own derivatives. An offset never changes
   the mip level, and the offset seams have no derivative spike.
3. Blends with `W = w^7 · lerp(1, luma, 0.6)`, normalised. The power
   sharpens the blend toward the nearest vertex. The luminance term lets
   the bright features of one copy win over the flat parts of another,
   so the blend does not look washed out. Alpha blends with the same
   weights.

The offset hash is an integer one, so D3D11, Metal and the C reference
get the same bits:

- `q = uint2(v) * (1597334673, 3812015801)`
- `n = (q.x ^ q.y) * 1597334673`
- `offset = (n >> 16, (n * 3812015801) >> 16) / 65536`, the high bits
  of each product (all arithmetic mod 2^32).

The offset is in whole texture units modulo 1. Under WRAP every offset
reads valid texels, so only a stage that wraps on both axes takes the
hex path (D2).

There is no rotation. The game's tiles carry baked light and shadow
direction, and a rotated copy would light the ground from four sides.
The hex cell is about 0.58 of the texture across, which is Mikkelsen's
default rate.

The C reference `src/d3d/nv2a_hex_tile.h` has the same math. The ctest
checks that:
- the weights sum to 1;
- each vertex's weight is 1 at the vertex and 0 at the far edge;
- the blend is continuous across cell edges, because neighbours share
  vertices;
- the hash is deterministic and in [0, 1).

The shader texts carry the same constants, and the split ctests check
them.

## D2. Where it branches

The hex variant changes only the plain 2D stage paths of the combiner
shaders: the final `else` path and the snap_2d path's non-snapped sample.
Bump-env, dot-product, cube, 3D, clip and pass-through stages never take
it.

In that variant, a plain 2D stage takes `t` and its `ddx`/`ddy` before
the snap, in uniform flow. It then branches on `tex_detile[i] != 0`:
- `tex_detile[i]` is one uint per stage in its own constant buffer
  (D3D11 `cbuffer TexDetile : register(b4)`, Metal
  `constant uint4 &tex_detile [[buffer(3)]]`);
- the branch is uniform: the same value for the whole draw, as in the
  snap branch on `tex_scale[n].z`;
- a flagged stage calls `nv2a_hex`, and any other stage runs the stock
  sample.

The CPU (`detile_mask` in each backend) clears a stage's flag in these
cases, so the snap and the offset never meet the hex path:
- it reads a render target;
- it has a snap scale (`tex_scale[n].z != 0`, as for linear formats and
  2D-snapped batches) or a hor+ read (`tex_scale[n].w != 0`);
- it is bound as a cube: D3D11 reads the draw's `flat_mask`, Metal asks
  `nv2a_stage_cube_bind` for the stage's mode;
- its address mode is not wrap on both U and V (`nv2a_hex_wrap_ok`).
  The trace that marks a tile may never have seen it bound with clamp
  or mirror, and a copy shifted across a clamped edge smears the border
  texels.

`nv2a_ps_consts` (560 bytes, pinned by static asserts) and Metal's
`MsPsConsts` stay as they are.

## D3. Variant selection

The combiner key's word 36 gets bit 0x20 (`NV2ACombinerState.hex_tile`).
It is set for a draw when all three hold:
- `textures.detile` is on;
- it is a combiner draw;
- at least one stage of the draw binds a texture-cache entry uploaded
  from a pack entry with `XRTP_FLAG_DETILE_HEX`.

This adds a shader variant, not a branch in the stock text: the stock
text must stay byte-identical (D8), so its state hash and its cached
shaders do not change. A hex variant takes a slot in the same caches as
the stock one (D3D11 `RC_MAX`, 64 entries; Metal `FS_MAX`, 512).

The stage mask is not in the key: it is the buffer's contents. One
combiner state therefore has at most two texts, stock and hex. Draws
with no marked entry keep the stock shader even with the option on.

Metal picks the batch's function before it binds the stages (the
bindings depend on it), then computes the mask from what it bound and,
for a hex draw, picks again with the bit set. That compiles the hex
variant once, plus the stock variant if it was not cached already.

If the hex variant does not compile, the draw takes the same state's
stock shader, never `stages_flat` (D3D11) or `fs_basic` (Metal). Both
caches remember the failure, so the compile is not retried each draw.

- **D3D11:** a 16-byte dynamic buffer, written only when the mask
  changes and bound at b4 only for a hex-variant draw.
- **Metal:** `setFragmentBytes` at index 3, only for a hex-variant draw.

## D4. The mark

The backends' `tex_upload` stores the mark on the texture-cache entry
(`TexEntry.pack_detile`) from the pack entry it uploaded. A guest upload
(a pack miss, an entry refused, `textures.world = off`) has no mark.
A pack change bumps `nv2a_tex_pack_gen`, which re-uploads, so the mark
follows the pack.

## D5. Pack format v4

v4 is v3 plus entry flag bit 6, `XRTP_FLAG_DETILE_HEX`. The bit is legal
only on kind 3 (world): v4 refuses it on any other kind. v1 to v3 refuse
it as an unknown flag, so an older reader refuses a v4 pack rather than
dropping the mark in silence. The CLI writes v4 only when at least one
entry is marked, so stock packs stay v3 and keep their bytes and hashes.
`nv2a_tex_pack_detile_count()` feeds the log line.

## D6. The CLI rule

`detile = "hex"` is a row key, like `tone`. `detile = "none"` unsets it.
`detile.applies(e, t)` holds only when:
- the entry's class is `world`;
- `edges.resolve` gives wrap on both axes;
- the trace kind is `tiles.TILE` (span over 1.25 on u and on v); an
  untraced entry is refused, so the rule needs `inventory --tiles`
  after a `tex_mag` trace;
- the texture is opaque: its lowest alpha is at least `OPAQUE_MIN`
  (250). Hex copies move the alpha with the colour, so alpha-test,
  colour-key and blend coverage would shift; alpha-only formats fall
  under the same rule;
- the guard passes.

**The guard** catches bricks, planks, tiles with grout and other
straight-line patterns. Per row of the source, it takes the mean
absolute vertical difference, and per column the horizontal one. A
straight joint makes a few rows (or columns) stand far above the rest.
The guard refuses an entry when the strongest row's or column's value
is over `LINE_RATIO` times that profile's median. The ratio is
calibrated on the BLiNX 2 world textures the trace calls tiles.

The guard misses patterns without a few dominant straight rows or
columns: tread plate, riveted panels, diagonal or herringbone courses,
soft mortar, dense courses, low-contrast joints and staggered joints.
A pack author turns such an entry off with `detile = "none"` on a
narrower rule.

A refused entry keeps its other treatment. `--list` says
`detile=hex` or `detile refused: <why>`. The manifest gets
`detile = "hex"` on the entries that carry it.

## D7. Cost

Only on flagged stages: three `SampleGrad` fetches instead of one
`Sample`, plus about 30 ALU (grid, hash, weights, luminance). Unflagged
stages in a hex-variant shader pay one uniform branch and the `ddx`/`ddy`
pair. Other shaders pay nothing. The A/B on the PC (D3D11 native)
measures flips/s with the option on and off over the same pad script.
A 25% drop is flagged.

## D8. Stock unchanged

- The split ctests check the stock HLSL and MSL texts:
  - with `hex_tile = 0`, the text has no `nv2a_hex`, no `TexDetile` and
    no `tex_detile`;
  - the text is byte-identical to the one built before the change, by
    the same state hash.
- The option defaults off, and with it off no key bit is set and no
  buffer is bound.
- Stock goldens run with the option off (the default), on D3D11 on the
  PC and on Metal on the Mac, and must pass unchanged.
