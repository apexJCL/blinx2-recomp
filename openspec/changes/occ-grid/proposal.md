# Visibility counts at guest resolution above 1x (occ_grid)

## Why

BLiNX 2's sun flare (and every NV2A visibility test) reads a pixel count
the title turns into a fade: `gfx_flare_vis_read_site` divides the count by
the test quad's area, over quads of 1-30 pixels. Above 1x the toolkit
counted host pixels and divided by n². That is not the 1x count: a block
partly covered at an edge reads 1 at 3x and 0 at 1x. Over BLiNX 2's clip2
(stage 1-1, 14 953 results), 80 of 1901 visible results flip to hidden or
back at 2x, 3x and 4x.

In online co-op that is a desync: two players at different render scales
write different values into guest RAM. Phase A of coop-indep-settings
 papered over it by making every result visible in a mixed-scale
session, so flares shine through walls there.

The spike (`notes/glare-occ/findings.md`) found the cause and an
exact fix. Every vertex is snapped to the NV2A's 1/16 guest-pixel grid
before the scale. So a host pixel whose centre is a guest pixel centre
rasterises exactly as 1x does.

## What changes

- **Toolkit, shared** (`nv2a_backend_common`): `nv2a_occ_grid_fit` moves a
  batch's placement so guest pixel centres are host pixel centres (half a
  host pixel at even scales, none at odd), with hor+ pads included, and
  names the centre's index in its n x n block. Also new:
  `nv2a_occ_grid_scale`, `nv2a_occ_grid_batch`, `nv2a_occ_grid_alpha_lo`
  and `nv2a_occ_grid_pick`. A new ctest, `tests/occ_grid`.
- **Metal, D3D11, GLES:** above 1x, every batch on a whole-scaled target
  is placed by the fit. A test's bounding draw (writes nothing, keeps every
  fragment) takes a fragment shader that keeps only the guest-centre
  pixels, and its count is taken as a guest count.
- **Two-sample alpha (alpha_lo):** an alpha-tested batch that writes depth
  runs its texture fetches and combiners twice. The first run takes every
  stage's LOD log2 n coarser (the mip level 1x would use) and its alpha
  feeds the alpha test. The second run is the stock one and gives the
  colour. The depth a later test reads is 1x's, and foliage keeps its
  scaled-mip look. The emitters (MSL, HLSL, GLSL) and the basic shaders
  each get the variant through `NV2ACombinerState.alpha_lo`. The stock
  text is unchanged when it is 0.
- **Default:** on above 1x (an approved exception to opt-in: it fixes a
  scale-dependent guest-visible result). `RECOMP_DEBUG=occ_grid=0`
  restores the old count. 1x and the CPU rasteriser are untouched.
- **Netplay:** the handshake carries `~det.occ_grid` (not compared). When
  both peers have it, a mixed-scale session keeps the GPU's answer under
  occ_bool, so flares hide behind walls. Phase A's forced-visible rule
  stays as the fallback for a pair where one has it off.
- **`occ_fixed=shadow`** (debug): the title sees visible while the GPU
  still counts and `occ_log` records the counts. This holds one guest
  state across runs, so two scales' counts compare report by report.

## Impact

- Goldens run at 1x and do not change.
- Above 1x, the raster of an even scale moves half a host pixel (a quarter
  of a guest pixel at 2x).
- Foliage cutouts keep their look; only the alpha test's alpha comes from
  the coarser mip.
- Cost: shader text only, plus a second texture pass on alpha-tested depth
  writers above 1x.
