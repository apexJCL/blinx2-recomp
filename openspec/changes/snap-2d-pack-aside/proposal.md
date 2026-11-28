## Why

`render.snap_2d` (`RECOMP_RENDER_SNAP_2D`) samples each bilinear texture of a
centred 2D batch at its guest pixel's 1x sample point, so WRAP tiles show no
seam above render scale 1. The spike found that it spoils textures
the texture pack replaced at N times their size:

- the 4x re-rendered font (LOAD GAME save names) goes hard-edged with uneven
  strokes: one bilinear sample at the 1x point falls between pack texels;
- 2x text loses what the pack added and looks as stock, in 2x2 boxes;
- 3x art fringes.

The seam the snap is for spans half a texel. On an N-times entry that is
half a pack texel, 1/N of the stock line. With the probe (toolkit
`probe/text-pack-snap`, 07040e3b) leaving pack stages alone, BLiNX 2's loading
screen showed only the faint line the pack shows with the snap off
(follows that line up).

## What Changes

Toolkit, game-agnostic (no per-game code):

- **The snap steps aside for pack stages**: a stage whose texture the pack
  replaced at a whole multiple above 1 (`nv2a_stage_pack_scale` > 1) joins the
  keep mask of `nv2a_ps_consts_snap`, as a render target's stage already
  does, and keeps the `.z` that `nv2a_ps_consts_fill` gave it: it samples as
  with the snap off. Every other stage of the batch still snaps.
- One helper, `nv2a_snap_pack_aside(pack_scale)`, in
  `nv2a_backend_common.h`, used by D3D11 (`setup_pixel`, `lm.scale`) and Metal
  (`metal_on_draw`, `s_stage_pack`). The CPU path has no snap and is
  untouched.
- `nv2a_ps_consts_snap`'s `rt_mask` parameter becomes `keep`; no signature
  change.
- Docs: toolkit `docs/runtime/config.md` (`render.snap_2d` row and the
  paragraph), the menu help for "2D on guest grid", and cat `docs/env.md`
  (`RECOMP_RENDER_SNAP_2D` row).

## Impact

- Stock is unchanged: with no pack every stage's pack scale is 1, and with
  the snap off the function is not called.
- Goldens run with no pack and snap off: byte-identical.
- Overlap: palette-pack changes the texture upload code; this
  change touches only the snap decision next to it.
