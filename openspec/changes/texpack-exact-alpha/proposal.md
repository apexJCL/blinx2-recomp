## Why

The split-alpha path of `xbr enhance textures build` sends a texture's alpha
to the upscaler as a grey image and takes the model's red channel back as
alpha. A CNN never gives a flat black back as 0 or a flat white as 255:
Upscayl's `high-fidelity-4x` leaves alpha 1 to 8 over every clear texel and
247 to 254 inside opaque areas, and `realesr-animevideov3` and the Lanczos
shrink ring a few levels past an edge. The game reads those values:

- **Blends** draw alpha 1 to 8 as a faint film where stock draws nothing.
- **Alpha tests** with a low reference pass it. Auto Modellista's hub cap
  samples a wheel texture where stock alpha is 0, so in stock the wheel's
  logo shows through it; with the pack the cap drew a dark disc over the logo.
  Its fix was per rule, `alpha = "binary"` on the wheel textures
  (AM `texpack/am-split` 6a75c95), which turns every soft edge of those
  textures into a hard one.
- An opaque area at 252 to 254 lets a blended surface show what is behind it.

The defect is general (it comes from the pipeline, not one texture), so the
fix belongs in the CLI. Measured over the three games' current packs (see
design.md), most textures with a clear or opaque area come out with
non-exact alpha there.

## What Changes

CLI (`xbr enhance textures`), game-agnostic:

- **Exact alpha after the upscale, on by default.** After the upscaler, the
  shrink, the recombine and the crop, and before `binary`, the mips and the
  encode, each output pixel whose stock bilinear sample would read alpha
  exactly 0 (every source texel the sample weighs is 0) gets 0, and exactly
  255 likewise. Pixels where the source mixes values (a cutout's edge, a
  glow's falloff) keep the upscaler's alpha. The colour is not touched.
- **`alpha_exact = false`**, a new class and rule key, turns it off for an
  entry; the build record then says `alpha_exact = false` for it, and
  `--list` shows it. The key is in the treatment, so in the pack's input key.
- A `build-logs/timings.json` row `exact alpha`.
- **An unnamed exact palette entry takes its plane's names.** A P8
  picture's exact entry (one palette's texels) that only a dump saw has no
  file name, so it fell to the default class, `world`, and no name rule
  reached it, while its index plane's recolour entry, named by the file, was
  `ui` or `text`. In Auto Modellista `cockpit.bin/6`, `mtr_450.bin/0` and
  `/1` (HUD) and two text pictures went through the world model this way
  (and got its film). The inventory now gives such an entry
  `plane_origins`, its plane's file origins (same size only), used for the
  class, language, font atlas and rules only (never to read texels); a
  build, estimate or package plan over an older inventory fills them in and
  classifies those entries again.
- A recolour entry's probes take the source's value wherever the sample
  reads one index, so the plane path is exact too.
- `docs/texture-pack.md` and the changelog say what it does and that a
  rebuild changes the bytes of every entry with alpha.

No runtime or toolkit change. Stock game behaviour is unchanged: the change
is in pack output only.

## Impact

- Rebuilt packs change bytes for every entry with alpha (a new CLI version
  already rebuilds every pack). Opaque entries are unchanged.
- The AM wheel rules can drop `alpha = "binary"` (follow-up in the AM repo,
  not this change).
- Inventories: the AM inventory gains `plane_origins` on 444 exact entries;
  5 change class (3 to `ui`, 2 to `text`).
- Code: `enhance/alpha.py`, `enhance/build.py`, `enhance/textures_cfg.py`,
  `enhance/pack.py`, `enhance/preview.py`, `enhance/classes.py`,
  `enhance/inventory.py`, `enhance/textures.py`; tests
  `tests/test_enhance_exact_alpha.py`.
- The tracker item. Related: the tracker item (the AM wheels), the tracker item (alpha-0
  colour classifier and graded alpha).
