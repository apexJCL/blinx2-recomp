## Context

`nv2a_ps_consts_fill` sets each stage's `tex_scale[k].z` to
`nv2a_uv_snap(t, n, 0)`: `n` for a linear (rect) format, the unity-blit snap
movies need, else 0. When `render.snap_2d` is on and the batch is a centred
2D one, `nv2a_ps_consts_snap(pc, st, mask, n, flat2d)` rewrites `.z` to
`nv2a_uv_snap(t, n, flat2d)` (`-n` for a bilinear stage of a flat 2D batch)
for every stage not in the mask. The mask held the render-target stages.

## Decisions

- **D1. Pack stages join the mask.** A stage in the mask keeps the fill's
  `.z`, so it samples exactly as with the snap off; no new shader path, no
  new constant. Alternative considered, not built: snapping to the pack
  texel grid (1/N of a guest pixel). It needs the scale in the shader and
  a second snap mode, for a seam already 1/N of the stock line; the probe
  (07040e3b) showed "as with the snap off" leaves only the faint line.
- **D2. The decision is one helper**, `nv2a_snap_pack_aside(pack_scale)`,
  true above 1. Both backends call it with the scale they already keep per
  stage: D3D11 `lm.scale[n]` (reset to 1 per stage in the bind loop, kept on
  a memo hit), Metal `s_stage_pack[k][0]` (reset per draw, filled by
  `stage_from_cache`). `nv2a_stage_pack_scale` returns 1 for an entry that
  is the guest size, not a whole multiple, or 16x and above
  (`NV2A_STAGE_LOD_SCALE_MAX` is 15), so those stay snapped as stock
  textures. The scale reads the width only: a 128x64 entry over a 64x64
  texture counts as 2x and steps aside.
- **D3. No new switch.** The snap exists to fix seams the guest art shows at
  host rate; a pack entry has its own pixels at that rate. A player wanting
  the old behaviour has no case for it (crops), so it is not a
  setting.

## Risks

- A pack entry's tile seam shows with the snap on, at 1/N the stock width
  (tracks the loading screen's tile line).
- **Hex detile.** `detile_mask` (D3D11 `nv2a_pb_d3d11.c`
  `detile_mask`, Metal `nv2a_pb_metal.m` likewise) detiles a stage only
  when `tex_scale.z == 0`. Before this change a detile-flagged pack entry
  in a snapped 2D batch had `.z = -N` and was skipped; now it keeps the
  fill's `.z = 0`, so with `textures.detile` on it is detiled in snapped
  2D batches too. That is what it does with the snap off, the rule this
  change follows. It fits the hex-tile-sampling design: the hex variant
  covers "the snap_2d path's non-snapped sample", and `detile_mask` clears
  the flag on a snap scale only so the snap and the offset never meet;
  a pack-aside stage has no snap. The flag is legal on world entries
  only (XRTP v4), which reach 2D batches rarely.
- A batch mixing a pack stage and a stock stage snaps only the stock one;
  the two sample at different points. No such batch was seen in BLiNX 2's
  menus; the combiner blends them as with the snap off for the pack stage.
