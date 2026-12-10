## ADDED Requirements

### Requirement: Exact alpha 0 and 255 survive the upscale
This extends the texture-upscale change's "Alpha, edges, mip chains, encoding
and size limits". For every entry whose source has alpha (not every texel
255), after the upscaler, the down-to-scale, the recombine of a split, the
dering clamp and the crop, and before a `binary` threshold, the mip chain and
the encode, the builder SHALL set an output pixel's alpha to 0 when every
source texel a bilinear sample at that pixel's centre weighs has alpha 0,
and to 255 when every such texel has alpha 255. Past the texture's edge the
sample SHALL follow the entry's address mode (`wrap` wraps; `clamp`, `mirror`,
`border` and a cell's border clamp, so within half a source texel of a cell
or `border` boundary the restore may snap where the game's sample mixes). Every other pixel SHALL keep the upscaler's
alpha, and no pixel's colour SHALL change. A recolour entry's two probes
SHALL instead be set to the source's value, all four channels, wherever the
sample reads one source value, before the decomposition. A wholly opaque
source SHALL come back with alpha 255 everywhere. The outline-font fit's
glyphs are drawn, not upscaled, and SHALL NOT be restored. This SHALL be on by default for
every class, upscaler and alpha mode. `alpha_exact = false` in a class or
rule SHALL turn it off for the entries it covers; the key SHALL be validated
as a boolean, SHALL be part of the pack's input key, SHALL be shown by
`--list` when false, and the build record SHALL write `alpha_exact = false`
in each such entry's table.

#### Scenario: A model's film over a cutout goes
- **WHEN** a 16x16 texture with an opaque square on alpha 0 is built at 4x by an RGB model in `split` mode that returns alpha 1 to 8 over the clear area and 247 to 254 inside the square
- **THEN** every output pixel whose bilinear sample reads only clear texels has alpha 0, every one that reads only opaque texels has 255, and every other pixel has the model's alpha

#### Scenario: A soft edge keeps its gradient
- **WHEN** a radial glow (alpha 255 at the centre falling to 0 at the rim) is built with the default
- **THEN** only pixels whose sample reads only 0 or only 255 change, and the falloff between keeps the model's values

#### Scenario: Colour under alpha 0 is kept
- **WHEN** a texture whose clear texels hold an image (colour_defined) is built
- **THEN** the output's colour channels equal those of the same build with `alpha_exact = false`

#### Scenario: DXT1 one-bit alpha through BC3
- **WHEN** a DXT1 texture in its three-colour mode (index 3 transparent) is built and encoded as BC3
- **THEN** the decoded BC3 level 0 has alpha 0 and 255 wherever the source samples exactly that

#### Scenario: The wheel hub reads clear without binary
- **WHEN** a 64x64 texture whose left half is opaque and whose right half is clear but for a ring is built at 2x with `alpha = "split"`, whole or as `cells` of 32x64, with no `binary`
- **THEN** the pixels at u 0.52 to 0.56 and mid-height have alpha 0

#### Scenario: Binary thresholds after the exact values
- **WHEN** a cutout is built with `alpha = "binary"`
- **THEN** its alpha is 0 or 255 only, and 0 and 255 wherever the source samples exactly that

#### Scenario: The plane path and the exact path agree
- **WHEN** a P8 picture is built both as its recolour entry and as one palette's exact entry
- **THEN** both have alpha 0 wherever the source samples exactly 0 and 255 wherever it samples exactly 255: the exact entry through the restore, the recolour entry through its index pairs, read from probes set to the source's value wherever the sample reads one index

#### Scenario: The escape hatch
- **WHEN** a rule sets `alpha_exact = false`
- **THEN** its entries keep the upscaler's alpha, `--list` shows `alpha_exact=false`, the record writes `alpha_exact = false` for each, and the input key differs from the same rule without the key

### Requirement: An unnamed exact palette entry is classed by its plane
An exact palette entry with no origin of its own (only a dump saw it) whose
`plane` is a recolour entry with origins and the entry's own size SHALL
carry `plane_origins`, the plane's file origins (source and name), and
SHALL be classed as the plane is: class, language, font atlas, the `world`
name list's exclusion and the class and rule treatment those names give. A
`hash:` rule SHALL still match the entry's own hash. The origins SHALL be
used for classing only: the build SHALL NOT read
the entry's texels from the plane's file. An inventory written before this
SHALL get the origins, and those entries their class again, when `enhance
textures build`, `--list`, `estimate` or the package plan loads it. An exact entry with a name
of its own SHALL keep its own names.

#### Scenario: A HUD picture's palette leaves the world class
- **WHEN** a recolour entry named `hud/cockpit.bin/6` is `ui` by the game's class patterns and one of its palettes' exact entries has no name
- **THEN** the exact entry's class is `ui`, a rule `hud/cockpit*` applies to it, and its origins stay empty

#### Scenario: A named exact entry keeps its names
- **WHEN** the exact entry has an origin of its own
- **THEN** it gets no `plane_origins` and its class follows its own names

#### Scenario: A language archive's palette keeps its language
- **WHEN** the plane comes from the `jp` archive and the coverage picks `en`
- **THEN** the exact entry's language is `jp` and it is skipped ("language jp not picked")

#### Scenario: The font atlas's palette is a font
- **WHEN** the plane is the game's `font_atlas`
- **THEN** the exact entry's class is `font`
