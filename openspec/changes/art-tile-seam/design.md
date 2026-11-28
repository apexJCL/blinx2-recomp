# Design

## D1: an apron, not a joint upscale

Upscaling the tiles as one picture and cutting it back needs their layout
(where each tile sits) and makes one job of many entries, across the pool
and the batch backends. An apron needs only each edge's neighbour: the pad
already exists (8 texels, `edges.PAD`, past any built-in kernel's reach and
the models' receptive field at the joint), so the job, the crop, the cache
key and the batching stay per entry. Inside the 8 texels the result at the
joint equals the whole picture's upscale (`test_the_apron_makes_the_joint_the_whole_pictures`:
zero difference over the first 6 output columns with Lanczos).

## D2: adjacency from the texels and the names

No runtime record says which textures are drawn against which; a new trace
of draw adjacency would cost a toolkit change and a dump for every player's
build. The texels say it well enough:

- **Family:** the first origin's source, then its name but the last `_` or
  `-` part (`media:dds/h_b2_gasyan`). The tail comes off the name alone: a
  source's own separator (`media/load_a.xpr`) is no tile's place, and taken
  from the joined string it pooled names without one across sources. Game-agnostic: a picture cut into files is
  named as one. A family of one, or past 48 members (a directory, not a
  picture), is left out.
- **Score:** mean change of RGBA (of 255) between an edge's line and a
  candidate's facing line, of equal length. Two fully clear texels count as
  equal: DXT leaves noise under alpha 0 that nothing draws, and scored, a
  clear edge looked busy and could pair.
- **Pair** only when the edge is busy (mean change along it 1.0 or more: a
  plain edge continues every plain edge), the best candidate's score is 8 or
  less (or twice the edge's inner step), the best is at most half the second
  best, and the best is not the tile's own far edge (a texture that repeats
  keeps its wrap). Each side is decided on its own: y01's right edge
  continues its own left as well as y03's (1.32 against 1.37), so it keeps
  its wrap, while y03's left edge picks y01 (1.37 against 3.51).

- **Neither side picks elsewhere:** A's right takes B's texels unless B's
  left picks a third tile or is plain, and an edge two tiles both pick pairs
  with neither. Picking A back is not required: y01's right picks nothing
  (its own left, 1.32, against y03's 1.37) and y03's left must still take
  y01, the joint of the bug. A plain facing edge is a flat line, not a
  continuation: `sav_highlight`'s bottom (busy 0.20) under `sav_waku`'s top,
  and `fukidasi02`'s right (0.00), are laid over, not beside. The seven
  frames of the save icon (`z_p2_*`) share a border and each picks frame
  06's edge, but no frame is drawn beside another. (The review asked for
  strict mutual picks; on the PC that dropped y03's left, 11 edges of 7.)

On the 16 stock gasyan tiles this pairs y01|y03|y04|y02, b00|b01 and
p00|p01|p03 (aprons on b00, b01, p01, p03, y02, y03, y04; y01's right keeps
its wrap). No other gasyan edge pairs.

**Drawn 2D only.** Over BLiNX 2's whole media the score alone pairs edges in
37 families: wall, hull and fur textures whose siblings continue an edge by
chance, and an apron there would take a repeating tile's wrap away. An entry
takes part when every scene that drew it drew it 2D (`drawn_2d = true`), or
when a rule sets `seams = true` (a build without dumps, where `drawn_2d` is
unknown); `drawn_2d = false` or `seams = false` keeps it out. With the 2D fact
4 families pair on the score: the loading screen, the save frame (`sav_waku`
top from `sav_highlight`), a split speech bubble (`fukidasi01|02`) and the
save icon. The pairing rules keep the loading screen's alone (12 edges of 7
tiles): the save frame and the bubble meet a plain edge, the icon's frames
share one.

## D3: what the apron holds

A side's apron runs on into the pad's two corners as the tile's own edge
does there (the tile's mode along the side), and the corner between two
aprons holds the tile across both joints, when the two ways round (across
then down, down then across) reach the same one. Corners kept as the mode's
texels (review, first cut) left a stub of the old line at each end of a
joint: a 2x Lanczos joint against the whole picture's upscale was off by
8, 4, 2, 1 in the first rows and 1 to 9 in the last; now 0 in every row.

The neighbour's texels as decoded, before its own tone flatten (a tile with
`tone` keeps the neighbour's raw texels; tone is for world tiles that
repeat, which do not pair). Under the alpha split, the colour under clear
texels of the apron is put back as the tile's own (`alpha.extend_colour`).

## D3b: the chain stops at the guest's levels

The apron fixes the top level only: the chain is built from the cropped
result, and the runtime samples every level with the guest's wrap, so past
the top the half texel beyond the joint reads the level's own far edge. On
the PC at render scale 2 a full chain (the world class's) drew the line again
from level 1 (column mean 107.2 against 112 around it), at 1 too (106.2); a
pack with the guest's one level matched stock at RS1, RS2 and RS3. A tile
with an apron therefore keeps the guest's own levels (`full` acts as `keep`).
A guest-sized chain (`mips = "guest"`, the tracker item's text) is a glyph sheet's,
blended as it shrinks; capping it would undo that, so such an entry takes no
apron. The build says how many chains it kept; `--list` marks the entries
that may take an apron `seams?` (the texels decide at build time), and the
estimate counts their whole chain. The cost is plain bilinear minification of a 3x top level at
render scale 1, on screens drawn once, still.

## D4: the input key

The aprons are derived from game files, the config and the CLI, which the key
already holds; they ride a copy of the treatment handed to the job, so the
picked treatment (the key's) never holds texels.
