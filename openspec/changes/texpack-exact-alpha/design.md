## Context

Where alpha goes in `xbr enhance textures build` (CLI main ed7cce0, which
holds 7c577b4 as 834d2d5), per upscaler and alpha mode:

| path | alpha in | alpha out |
|---|---|---|
| `split` (default every class), CNN (`high-fidelity-4x`, `realesr-animevideov3`, ...) | the alpha as an opaque grey image, padded | the model's red channel; a CNN rounds a flat 0 up and a flat 255 down |
| `split`, built-in `lanczos` | the same grey image | 3-lobe Lanczos: exact on flat areas, rings next to an edge (the negative lobe clamps to 0, the second lobe leaves a few levels 2 to 3 texels out) |
| `split`, `xbr`, `nearest`, `box`, `epx` | the same | picks or blends source values: flat areas stay exact |
| any model whose native scale is over the target | as above | then the premultiplied Lanczos shrink (`resample`), with its ringing |
| `native` (`rgba` upscalers only) | RGBA | as the upscaler; Lanczos runs premultiplied |
| `binary` | as `split` | then a threshold chosen to keep the source's coverage within 1% |
| `dering = true` | | each value clamped to its source texel's 3x3 window of what was sent: a flat area's ring goes, but nothing within a texel of an edge |
| `sharpen` | | colour only; alpha is never sharpened |
| mips | | 2x2 box of the base: inherits whatever the base has |
| BC3 | | eight-value alpha with the block's max and min as endpoints: 0 and 255 survive if the base has them |

So the film comes from the model (or a shrink) and nothing after it takes
it away but `binary`, which also hardens every soft edge.

`alpha = "binary"` today (alpha.py `binarize`): the threshold whose share
of texels at or over it is nearest the source's share at or over 128, ties
to the lowest threshold. The default is `split` for every class; `native`
falls back to `split` for an RGB model or a texture whose clear texels hold
an image.

### Measured on the current packs

`runs/texpack-exact-alpha/tools/measure.py` decodes each pack entry's level 0
(the real output: model, shrink, recombine, sharpen, BC3) and the entry's
source texels (from the game files or the dump, as the build reads them), and
counts the output pixels whose stock bilinear sample reads only clear texels
but whose alpha is not 0, and the same for 255. Per entry with any 0 or 255
texel and not wholly opaque:

Texture counts: "with exact alpha" has any source texel at 0 or 255 and is
not wholly opaque; "off" has at least one pixel the source samples as
exactly 0 (or 255) that is not. Pixel counts are over those pixels; "worst"
is the highest alpha found where stock reads exactly 0.

| game, pack | upscaler | textures with exact alpha | off (any / over clear / over opaque) | clear pixels off | opaque pixels off | worst |
|---|---|---|---|---|---|---|
| AM world split (20261204) | `high-fidelity-4x` | 576 | 576 / 576 / 569 | 100.0% | 63.2% | 174 |
| | `realesr-animevideov3` | 6 | 6 / 6 / 6 | 6.9% | 7.3% | 36 |
| | `lanczos` | 8 | 7 / 7 / 4 | 4.9% | 14.5% | 36 |
| | `xbr` | 4 | 0 | 0 | 0 | 0 |
| AM ui pack | `xbr` (385), atlas (1) | 386 | 0 | 0 | 0 | 0 |
| BLiNX 1 split (20261203) | `high-fidelity-4x` | 297 | 296 / 284 / 220 | 100.0% | 62.6% | 255 |
| | `realesr-animevideov3` | 46 | 45 / 43 / 43 | 7.2% | 39.1% | 11 |
| | `lanczos` | 16 | 16 / 15 / 11 | 0.7% | 1.9% | 36 |
| | `xbr` | 1347 | 0 | 0 | 0 | 0 |
| BLiNX 2 world split (20261204) | `high-fidelity-4x` | 765 | 763 / 747 / 566 | 100.0% | 63.8% | 187 |
| | `realesr-animevideov3` | 148 | 145 / 121 / 139 | 1.2% | 11.2% | 39 |
| | `lanczos` | 85 | 79 / 79 / 14 | 2.4% | 9.8% | 7 |
| | `xbr` | 3898 | 0 | 0 | 0 | 0 |
| | font fit (atlas) | 1 | 1 | 0.7% | 3.6% | 255 |

All three games: 589 of 594 (AM world), 357 of 1707 (BLiNX 1) and 988 of
4897 (BLiNX 2) textures with exact alpha come out with non-exact values
there; every one off is a CNN or Lanczos entry, and `xbr` is always exact.
`high-fidelity-4x` (Upscayl) leaves a film over every clear pixel (alpha 2
to 8 typically) and pulls 63% of opaque pixels to 251 to 254; its worst
values (150 to 255) are foliage cutouts (`*tree1a*`) whose model grows the
leaves past the stock bilinear edge. The font fit row is the outline-font
render, which draws its own glyphs (not a defect).

The AM race HUD (`runs/am-hud/`, the HUD agent): the minimap's, lap
digits' and gauge's exact palette entries (563FA6A01A07CD39,
7DEAD9A12A44C258, 7BAE08A7E5DA3F30, all unnamed, so `world` and
`high-fidelity-4x`) have 100% of their clear pixels off here; each sprite
quad darkened the sky 152 to 146-150. Their recolour (plane) entries are
clean in those packs: a recolour entry's alpha comes from the palette
through index pairs, not from the model. A synthetic test shows the pairs
can still carry the film (decision 7), so the probes are restored too. Two
of the
three were `world` only because they had no name (see decision 10).

After the restore, every row is 0. These "after" counts are not end to end:
`--restore` applies restore_exact to the existing packs' decoded level 0
and re-encodes it as the entry was, which is what the build now does after
the crop, but no full pack was rebuilt (the Mac's disk). The end-to-end
evidence so far is the AM wheel rebuild below; a full rebuild of each game's
pack comes at task 3.2. The counts: 0 of 17.96 M clear and 61.8 M
opaque pixels off in AM, 0 of 135.9 M / 25.0 M in BLiNX 1, 0 of 742.7 M /
69.8 M in BLiNX 2. Raw data: `runs/texpack-exact-alpha/measure/`.

## Decisions

1. **The rule: the stock bilinear sample.** For output pixel (x, y) of an
   upscale of a w x h source to W x H, the centre in source texels is
   ((x + 0.5) w / W - 0.5, ...), and a bilinear sample there weighs the two
   texels around it on each axis (one, when the centre falls on a texel's
   centre, as at the middle of 3x). If every weighed texel has alpha 0, the
   output is 0; if every one has 255, it is 255; otherwise the upscaler's
   value stays. This is the set of points where the game, sampling the stock
   texture with its own bilinear filter, reads exactly 0 or 255, so the pack
   never shows alpha where stock shows none, nor lets through what stock
   covers. Scope: that holds inside the texture and past an edge the
   address mode repeats (`wrap`, `clamp`, `mirror`). At a `cells` border
   and a `border` address mode the restore clamps to the cell's or the
   image's own edge texel, while the game's sample there may mix in the
   neighbouring cell or the border colour: a pixel within half a source
   texel of such a boundary can be snapped where stock reads a mix. That
   is the same choice `cells` makes for the upscale (each cell its own
   picture), and `border` is padded as `clamp` already. It needs no threshold and no per-model tuning, and it is exact
   integer arithmetic (the centre in units of 1 / 2W), so packs stay the same
   bytes on any host.

   Rejected:
   - *The dering 3x3 window* (snap when the source texel's 3x3 is all 0):
     leaves a full source texel of film beyond every edge, 2 to 4 output
     pixels; the AM hub samples 1.3 to 3.2 texels past the seam, inside it
     only partly.
   - *A threshold* (output under T to 0, over 255 - T to 255): cuts a glow's
     real tail (its last levels are 1 to 8 too), and T would be per model
     (`high-fidelity-4x` leaves up to 8, its edges much more).
   - *Snap under T only inside exact regions*: the region test is what does
     the work; with it no T is needed, and the band's values are the
     model's own reading of the edge.
2. **Alpha tests.** The game's reference cuts inside the band between
   clear and opaque, where the upscaler's alpha stays: an alpha-tested edge
   moves only as far as the model moved it, at most a source texel. Outside
   the band the test reads exact 0 or 255 and passes or fails as stock does,
   whatever the reference. `binary` stays for a cutout the owner wants hard.
3. **Blended soft edges** keep their gradient: a glow, a cloud or a shadow
   blob has few texels at exactly 0 or 255 with only 0 or 255 around them,
   and only those move. Their tails at 1 to 8 in the source are not 0 and
   are never touched.
4. **DXT1 one-bit alpha** decodes to 0 and 255 only, so the rule restores
   every interior; the edge band stays soft (anti-aliased) and `encode =
   "auto"` makes it BC3, which keeps 0 and 255 (a block's endpoints). Making
   DXT1 sources binary on their own was rejected: some games blend them, and
   a hard edge at 2x to 4x shows stair steps; `binary` remains the owner's
   choice.
5. **Colour under alpha 0** is never touched. Under a pixel that becomes 0
   it is what the build put there before: the nearest opaque colour (split's
   `extend_colour`, and the shrink's), or the image of a `colour_defined`
   texture. The mips weigh colour by alpha, so it adds nothing to a level;
   bilinear in the game reads it only beside an edge, as before.
6. **Mips** are made from the restored base, so a 2x2 box over a clear area
   stays exactly 0 down the chain, and one over the band averages, as the
   guest's own levels do. No per-level restore against the source's levels:
   in clear and opaque areas it gives the same values, and the guest's levels
   are not the base's reference anyway.
7. **Where.** In `Job.finish`, per tile after the crop (a cell is sampled
   alone, clamped at its border, as `edges = "cells"` upscales it alone; an
   image by its address mode, `wrap` wrapping and `clamp` or `mirror`
   clamping, which are equal one texel past the edge), then `binary`. After
   `dering` and the shrink, so it takes their output too. The preview's
   window job carries the flag; its window clamps at its margin, outside the
   crop. A recolour entry's two probes (file and grey) take a stronger form,
   `restore_flat`: wherever the sample reads one source value (one index),
   the probe pixel is set to that value, all four channels, so the
   decomposition reads that index alone. Without it the model's film on
   the probes tipped flat runs into pairs with a weight toward the
   neighbour index, and the palette's alpha 0 came back as 1 to 8 there too
   (a 16x16 test picture under a filmy model: 304 clear and 196 opaque
   pixels off on the plane path, 0 after). The probes' mips are made from
   the restored probes, so the levels stay exact over flat runs.
   The font fit (`atlas`) draws its glyphs from an outline font over the
   upscale; its own alpha is the font renderer's antialiasing, not a model's
   film, and is not restored (correctly: it never came from the source's
   texels).
8. **Default on, with `alpha_exact = false`.** The CLAUDE.md rule "opt-in
   features default off and never change stock" is about what the game
   executes; this changes no stock behaviour, only what a pack holds, and
   packs are themselves opt-in. Off by default would leave every pack with a
   defect that shows in game, and every game to find it texture by texture.
   The restored output is closer to the source than the model's, so there is
   no taste being imposed. A new CLI version already rebuilds every pack (the
   CLI's tree is in the build key), so the changed bytes come with the
   upgrade. The key is the escape hatch for a texture where the model's own
   alpha is wanted (none known), and the record and `--list` name it.
9. **`binary`, `sharpen`, `edges = "cells"`.** `binary` thresholds after the
   restore, so its threshold never cuts into a clear or opaque area, and its
   coverage count sees clean areas. `sharpen` never touches alpha.
   `cells` restores per cell (decision 7). The AM wheel rules no longer need
   `binary`; with or without `cells` the hub reads clear (see Proof).

10. **Unnamed exact palette entries are classed by their plane.** A P8
   picture's exact entry that only a dump saw had no origin, so no class
   pattern or rule named it, and it fell to `world` (in AM: `cockpit.bin/6`,
   `mtr_450.bin/0` and `/1` and two text pictures). The inventory links it to
   its plane (`plane`, from the sidecar's `plane_hash` or the colour match),
   and the plane's recolour entry carries the file's origins (source and
   name), so the entry takes them as `plane_origins`, when the plane has the
   entry's own size (the hash names bytes; another size is another
   picture). `classes._named_by` reads them only when the entry has no
   origin of its own, and every classing read goes through it: the names
   (class patterns, the `world` list's exclusion, rules), the language (a
   language archive's palette is that language's, and skipped with another
   language picked, not shipped in every one) and the font atlas. A
   `hash:` rule still matches the entry's own hash. `sources_of` reads
   origins only, so the
   texels still come from the dump (the file's texels under its own palette
   would be another picture). Inventories already written get the names on
   load in build, `--list`, estimate and the package plan
   (`inherit_planes(entries, cfg)` classifies those entries again), so no
   inventory rebuild is needed. AM:
   444 exact entries take names, 5 change class (3 to `ui`, 2 to `text`).

## Cost

Integer Python, per output row: about 0.5 s per million source texels
(`exact alpha` in the AM wheel build's `timings.json`), against 63 s for the
down-to-scale, 3.2 s for BC3 and 615 s for `high-fidelity-4x`. The tests'
16x16 to 64x64 jobs take milliseconds.

## Proof

Everything under `runs/texpack-exact-alpha/` (private: game-derived).

**AM wheels without `binary`.** The wheel entries alone (the 346 of
`runs/am-texsplit/wheelfix`, same `--only`), built by this branch with the
AM config less its four `alpha = "binary"` lines (`wheels/cells`), and with
the config before 6a75c95, whole image and clamp (`wheels/whole`); each
patched into the world split pack with `patch_pack.py`. Civic Type R's
wheel (DADE7ECD11B2774A, car076.bin/31), level 0 alpha:

| build | hub area (u 0.52-0.56) | clear px not 0 | opaque px not 255 | soft levels |
|---|---|---|---|---|
| split pack (no fix) | 6 to 20 | 4688 / 4688 | 7549 / 9364 | 243 |
| `binary` + cells (6a75c95) | 0 | 0 | 0 | 0 |
| exact + cells, no binary | 0 | 0 | 0 | 217 |
| exact, whole image, no binary | 0 | 0 | 0 | 221 |

`proof/wheel-DADE7ECD11B2774A-alpha.png` shows the four alphas; the exact
ones keep the rim's anti-aliased edge that `binary` cuts to steps. In game
(Metal, Mac, RS3, `civic.pad` select-style, frames 09720 and 10200,
`proof/civic-hub-rs3-*.png`): stock, split, binary+cells, exact+cells and
exact-whole: the split pack's dark disc is gone and Honda's H shows through
the cap in both exact builds, as in stock and binary.

**Soft edges keep their gradient** (BLiNX 2 world pack, restore on the
decoded level 0, `proof/soft/`):

| texture | px to 0 | px to 255 | distinct soft levels before / after |
|---|---|---|---|
| `a_b2_wlightyellow_big.dds` (lamp glow, 128 -> 256) | 61900 | 0 | 190 / 190 |
| `flare2.dds` (64 -> 128) | 3572 | 3886 | 253 / 252 |
| `flare4.dds` (ring flare, 64 -> 128) | 11176 | 547 | 253 / 251 |

The glow's centre row before is `2 3 2 3 ... 3 4 18 26 30 36 ... 190 ...
26 23 11 4 2 2 3 ...`; after, the film outside is 0 and the ramp from 3, 4,
18 up to 190 and back to 4 is byte for byte the model's. A 2 to 3 film over
a whole lamp sprite is what a blend draws as a faint square.

## Risks

- A model that grows an edge outward (dilation) loses that growth past the
  stock bilinear limit: the cut follows stock coverage there. That is the
  intent, but an owner who liked a fatter edge sets `alpha_exact = false`.
- A pack rebuilt with this CLI differs from the previous one in every entry
  with alpha; `binary` entries change too (their threshold sees the clean
  areas).
