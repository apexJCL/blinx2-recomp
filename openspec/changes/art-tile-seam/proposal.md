# Tiled art keeps its joints in the texture pack

## Why

With the BLiNX 2 texture pack, the stage1-2 loading screen shows a faint
light vertical line at guest x≈104, and the band beside it steps.
It shows with `snap_2d` on and off; stock has no line.

The screen is drawn from the `dds/h_b2_gasyan_*` tiles (y00 to y04, p00 to
p03, b00 to b02, a00, maru, tom, tf): 2D, drawn once each, edge to edge.
Their sidecars record the address mode as wrap, so the pack build pads each
tile with its own far edge before the upscale (`edges.resolve`, auto). The
yellow band runs y01 | y03 | y04 | y02 (found from edge continuity, design
D2). y03's right column is black in the band's rows, so the wrap pad puts
black beside its left edge. The upscaler (realesr-general-x4v3 in the
showcase pack, but any kernel) bakes a dark first column and a bright
overshoot at columns 1 and 2 into the pack texels: stock rows 105 to 120 are
flat (189,132,13) on both sides of the joint, and the pack's y03 holds
(165,111,36), then (214,153,16), then flat by column 8. No sampler or snap
setting hides it, since it is in the texture. Across the joint the mean step
is 8.73 in the pack (inner 4.01) against 1.82 in stock (inner 0).

## What changes

- **CLI (`enhance/seams.py`, `build.py`, `edges.py`):** neighbour aprons.
  Before the pool, the build reads the texels of each family of candidate
  entries and pairs an edge with the texture whose facing edge continues it
  uniquely well. A paired edge's pad holds the neighbour's first 8 texels in
  place of the mode's; corners and unpaired edges keep the mode's pad. The
  upscale then sees the picture as the screen shows it, and the crop cuts
  back to the tile.
- **Who takes part:** entries every dump saw drawn 2D (`drawn_2d = true`),
  padded `auto` or `clamp`, whole (not `cells`), not recolour planes and not
  the font atlas. A treatment key `seams` (bool) in a class or a rule turns
  it off (`false`) or on for an entry no dump saw (`true`; never a 3D draw).
  An edge two tiles both pick (animation frames) pairs with neither.
- **Chain:** a tile with an apron keeps the guest's mip levels; a level below
  the top is sampled with the guest's wrap and blends its own far edge in at
  the joint.
- **Log:** "N edges of M textures padded with their neighbour's texels".
- **Docs:** `docs/texture-pack.md`.
- No toolkit, runtime or cat change. Stock (no pack) is unchanged; a pack
  changes only at the paired edges.

## Not changed

- The tracker item (`snap_2d` pack-aside), the tracker item (`font_gap`) and the tracker item
  (`mips = "guest"`) paths: the font atlas, cells and recolour entries do not
  take aprons, and the mip chain is built from the cropped result as before.
