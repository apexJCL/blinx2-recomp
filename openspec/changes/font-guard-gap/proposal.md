# Font glyphs keep the stock gap to their neighbours

## Why

The HUD pack redraws BLiNX 2's font atlas (`dds/font_arialnarrow_bold.dds`,
256x256, ten proportionally packed rows) in PT Sans Narrow Bold at 4x.
`game.toml` sets no `font_margin`, because the game's quads sample each
glyph's whole slot (hud-font-even-weight). So a redrawn glyph could fill
its slot up to the edge. A slot edge is the midpoint of the gap between
two glyphs, and the stock glyphs keep 0 to 2 texels of clear space before
it. At render scale 2 and 3 the quad of the glyph beside it samples a
footprint that reaches over that edge. It then picks up the neighbour's
ink as a dark speck, for example a tick above the "g" of "Nightsight" on
LOAD GAME: 'f', g's left neighbour in the atlas, drew its top
hook up to the edge. Stock glyphs do reach their slot edges (the ink, alpha
64 or more, on 37 of 296 sides; some coverage on both sides of 17 glyphs),
but where they do, the game shows it the same at every scale. The redraw
added ink at edges where the stock kept clear space.

## What changes

- **CLI (`enhance/atlas.py`):** a guard on each glyph's allowed box. The
  redrawn glyph's ink stays inside the columns of the stock glyph's ink
  box (alpha 64 or more, in its slot; design D1 says why not any
  coverage). So its ink is never nearer a neighbour than the stock ink
  is. The game-set `font_gap` caps how much of the stock
  clearance the guard keeps, in stock texels per side. Without the key
  the whole stock clearance is kept, and `font_gap = 0` is the old fit
  (the whole slot). Rows stay as they were: the vertical limit is the
  slot, because the band above and below a row is clear in the stock.
- **`font_margin`:** unchanged without `font_gap` (the slot cut to the
  stock ink box plus the margin); with `font_gap` the guard cuts it too.
- **Log:** with no `font_gap` and no `font_margin`, a note counts the
  glyphs shrunk over 8% and names `font_gap`.
- **Manifest:** `[enhance.hud] font_gap` (float, 0 or more, default none);
  `docs/manifest.md`.
- **cat `game.toml`:** `font_gap = 0.5` (see design D2), with the reason.
- BLiNX 1 is unchanged: it has no `font_rows`, so its font class goes
  through `[enhance.textures]` and never reaches the atlas redraw.

## Not in scope

- The game's own sampling: the quads keep sampling the whole slot.
- Vertical guard (design D3).
