## Context

- `atlas.measure` finds each glyph's slot (between the midpoints of the
  ink gaps, alpha 64 or more) and its stock ink box. `atlas.render` fits
  the redrawn glyph into an allowed box, which was the slot (no
  `font_margin`), and shrinks the glyph when it does not fit.
- Measured on the real atlas (CLI `main` 4c86c7a), 148 glyphs, 296
  sides: the stock ink keeps 0 to 2 texels to the slot edges, and reaches
  the edge on 37 sides. The old fit let the redrawn ink reach the edge
  where the stock kept clear, for example 'f' (1 texel in the stock),
  whose top hook showed as a tick over its right neighbour 'g'.

## Decisions

- **D1. The rule comes from the stock atlas, not a constant: its ink.**
  Per glyph and per side, the allowed edge is the stock ink box edge
  (alpha 64 or more, the `INK` that `measure` already uses). Any coverage
  (alpha over 0) was the first version; the review found it counted
  noise. The maximum alpha in the slot's edge column, on the 259 sides
  where the ink stays clear of it:
  - 0 on 211 sides;
  - 1 to 7, DXT5 noise;
  - 16 to 33, the fringe of a 1-texel ink gap that falls in the right
    glyph's slot (B/A, z/y, Ò/Ï, Ç/Ÿ, Æ/Ñ);
  - 13 to 62, a glyph's own anti-aliased column beside ink that stays a
    texel clear ('(' 56, '8' 61, 'à' 62, 'Ý' 55, 'Ì' 52).
  Any floor under 64 gives some side the whole slot, so no floor is
  "coverage that matters" short of the ink threshold itself. The faint
  column is what a bilinear footprint blends to almost nothing; the ink
  is what shows as a speck.
- **D2. A cap, set by the game (`font_gap`).** With the full stock
  clearance, thin and narrow glyphs shrink a lot, because PT Sans Narrow
  is wider than Arial Narrow there. The cap keeps at most `font_gap`
  texels of the stock clearance per side. On BLiNX 2, glyphs shrunk over
  the 8% that the log names:

  | `font_gap` | glyphs shrunk over 8% |
  |---|---|
  | 0 (old fit) | 2: g, ¿ (0.92) |
  | 0.25 | 4: adds Í 0.91, ï 0.90 |
  | 0.5 | 7: adds f 0.86, l 0.86, Í 0.86, Ï 0.89, ï 0.83 |
  | 0.75 | 11 |
  | 1 | 19 |
  | none (full) | 22: l 0.65, / 0.67, ï 0.69, f 0.72, ... |

  A cap that is not a whole number of pack pixels places the edge between
  them (0.5 is 1.5 px at RS3, 2 px in the 4x pack); the fit takes the
  float edge as it is, and the coverage rasteriser spreads it. The
  value is 0.5. The game samples the 4x pack minified through its mips,
  and a bilinear tap at the quad edge reaches half a texel of the level
  sampled past the slot edge: in stock texels 0.125 at level 0, 0.25 at
  level 1 (RS2 and RS3 blend levels 0 and 1) and 0.5 at level 2 (RS1).
  Levels 0 to 2 keep the slot edges, whole stock texels, on their texel
  grid, so half a stock texel holds at RS1 to RS3. The PC crops
  at RS2 and RS3 show the tick at 0 and none at 0.25 or 0.5
  ("Nightsight", and dialog lines with f, H, s, e), but 0.25 is under the
  level 2 reach. The
  crops back the value, and a check over the pack confirms
  every side's ink keeps min(stock clearance, cap). The constant stays in
  `game.toml`, never in the CLI.
- **D3. No vertical guard.** A version that also held the band coverage
  above and below shrank the ascenders and descenders badly ('Ò' to 0).
  The rows are apart in the stock, so the slot is the vertical limit.
- **D4. `font_margin`.** Without `font_gap` it is as before the guard:
  the slot cut to the stock ink box plus the margin. With `font_gap`, the
  guard cuts that box too. A game that set a margin keeps its output.
- **D5. The strict default names the knob.** With no `font_gap` and no
  `font_margin`, the log counts the glyphs shrunk over 8% and names
  `[enhance.hud] font_gap`.

## Risks

- Thinner 'f', 'l' and 'ï' at the chosen cap. The fit is still proportional and sharp; the
  notes log names every glyph shrunk over 8%.
