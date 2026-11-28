# Design

## Why upstream SMAA is a near no-op under librashader

The neighbourhood-blend pass reads the first pass's output by its alias,
`SMAA_Input`, with sub-pixel offsets. Which filter applies to that read
differs between the two runtimes:

- RetroArch (`gfx/drivers_shader/shader_vulkan.c`, the pass loop) samples a
  pass output with the filter of the pass that reads it.
- librashader 0.12 (`librashader-runtime-d3d11/src/filter_chain.rs`, and the
  Metal runtime the same way; unchanged on master) samples it with the filter
  of the pass that drew it.

Upstream `smaa.slangp` sets `filter_linear0 = false`, so under librashader the
blend reads `SMAA_Input` nearest and its offsets collapse onto one texel.
Measured with an offline Metal harness on six frames from four games: about
0.1% of pixels change, against about 10% with `filter_linear0 = true`. In
RetroArch that line changes nothing.

Options weighed:

1. **Fix it in our preset (chosen).** One line, correct on both runtimes.
2. **Wait for librashader.** It is a semantics difference, maybe deliberate;
   we report it (drafted issue, for the user to file) but do not depend on it.
3. **Patch slang-shaders.** A one-line upstream preset change would help every
   librashader user; offered in the report as the workaround.

The lookup textures follow SMAA's reading: `areaTex` bilinear, `searchTex`
point. `SMAASearchLength` puts its lookups on the search texture's texel
centres, so point and linear agree up to rounding (linear changed a few
hundred pixels per frame by 1 to 7 levels).

## Provenance

- `smaa-pass0/1/2.slang`: the slang port by Jonatas Esteves, Unlicense
  (SPDX lines).
- `SMAA.hlsl`: iryoku/smaa's original, MIT, with the fix from iryoku/smaa
  PR #11; the licence header is intact.
- `AreaTex.png`, `SearchTex.png`: compared texel by texel with iryoku/smaa
  (71c806a) `AreaTex.h` and `SearchTex.h`. SearchTex's red channel matches;
  AreaTex's red and green match but for one texel (x 159, y 0: 0,0 for
  66,61), and restoring it changes no output pixel. MIT; the licence ships
  beside them as `LICENSE-SMAA.txt` and in `LICENSES/MIT-SMAA.txt`.
- slang-shaders' `stock.slang` has no licence header, so the first pass is our
  own `xboxrecomp/passthrough.slang`.

## CAS

A port of `ffx_cas.h`'s no-scaling path, with `CAS_BETTER_DIAGONALS` and the
green channel's weight for all three channels (FidelityFX's default build),
in gamma space as the game draws it.

Even at sharpness 0, full CAS raised the HUD's gradient energy 1.5 to 1.8
times stock on the spike frames (the spike's prototype, at 0.6 with
per-channel weights, reached 2.4). Its sharpness knob cannot go lower, so a
`CAS_AMOUNT` parameter mixes the result with the input:

| `CAS_AMOUNT` (sharpness 0) | HUD gradient energy vs stock |
|---|---|
| 0.25 | 1.03 to 1.17 |
| 0.4 (default) | 1.04 to 1.29 |
| 0.5 | 1.05 to 1.37 |
| 1.0 | 1.11 to 1.82 |

## Stacking

Alone, librashader draws a preset's last pass at the viewport. Both presets
name their last pass's scale (`source`, 1.0), so inside a profile the
composer leaves it and the next stage gets the frame at its own size, with no
scaled flag. `present.shader_lines = auto` gives them the host frame (their
stems have no `crt` or `scanline`).
