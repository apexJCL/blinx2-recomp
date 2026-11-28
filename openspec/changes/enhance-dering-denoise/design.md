## Context

The tracker item's numbers (60 portrait and kao textures, 3x, PC RTX 2060):

| route | ring % | hf vs nearest |
|---|---|---|
| general-x4v3 (the pack) | 2.34 | 0.64 |
| general dn 0.25 | 1.17 | 0.86 |
| general-wdn-x4v3 | 0.95 | 0.86 |
| general + dering | 0 | 0.56 |
| general-wdn + dering | 0 | 0.72 |

ring: the share of output pixels more than 24 levels outside the source's 3x3
min/max. hf: mean |Laplacian| of luma.

## Decisions

1. **The clamp's reference is the image the upscaler was given**, not the raw
   texture. That image is already padded by the address mode (wrap, mirror,
   clamp) and split (colour with the clear texels' colour extended, alpha as
   grey), so the neighbourhood at an edge is the one the model saw, and the
   clamp needs no edge rules of its own. Its outer border (inside the pad, cut
   by the crop) repeats the edge texel.
2. **Where:** in `Job._down`, after the shrink from the model's native scale
   to the target scale and before the crop and the recombine. In `native`
   alpha mode it comes before `extend_colour` puts the colour back under clear
   texels: the reference holds the raw colour there, so a clamp after it would
   pull the put-back colour to the raw one again. Output pixel
   (x, y) at scale s takes the window of source texel (x // s, y // s), the
   nearest mapping. Every channel of every image is clamped, so an RGBA model
   or `resample` in `native` mode has its alpha clamped too, and a split
   alpha image is de-ringed like the colour.
3. **A row key**, beside `edges` and `alpha`, so a class or a name rule turns it
   on for the art that needs it. It applies to any upscaler. `xbr` and
   `nearest` only pick source colours, so at their own scale it is a no-op
   apart from the time; when the native scale is above the target, the
   Lanczos down-to-scale can overshoot, and the clamp takes that too. It is in
   the entry's resolved treatment, so it is in the rebuild key.
4. **Stdlib only:** separable 3-tap min/max over the source rows, then
   `map(min, map(max, row, lo), hi)` per output row. About 0.1 s for a
   128x128 at 3x.
5. **Denoise is a weight blend in the torch plugin**, as Real-ESRGAN's `-dn`:
   `w * general + (1 - w) * wdn` over the state dicts, the same SRVGG
   architecture, loaded through spandrel's restricted loader (never
   `torch.load` by hand). A blend of outputs would cost two runs and is not
   what Real-ESRGAN calls denoise strength. ncnn and the other command tools
   cannot blend weights, so `denoise` on any upscaler but the torch plugin is
   refused at config time.
6. **Partner file:** the path in `model` with `realesr-general-x4v3` replaced by
   `realesr-general-wdn-x4v3` (Real-ESRGAN's `inference_realesrgan.py` does the
   same), or `denoise_model` in the local file, which is a path and so the
   machine's. Its sha256 goes in the input key, so a new partner rebuilds.
   `denoise_sha256`, a tracked hash like `sha256`, pins it: the plugin's
   `--blend-expected-sha256` (the worker's `blend_expected_sha256`) refuses a
   partner that differs, unless `allow_model_mismatch`.
7. **Contract 1.1:** the plugin's `--blend PATH --blend-weight W` is a new
   optional flag. The CLI speaks 1.1 and still takes a 1.0 plugin, but refuses
   `denoise` with a 1.0 plugin, with the install line. The worker's `load`
   head carries `blend`, `blend_weight` and `blend_expected_sha256` from the
   same helper as the argv, so `xbr enhance serve` and a build through the
   worker blend as a one-shot run does. The plugin's report of
   `blend_sha256` and `blend_weight` goes into the record from both paths.
   The plugin's version goes to 0.2.0 with the contract.

## Risks

- A clamp also removes sharpening the owner wanted past the source's range.
  Opt-in per rule keeps that the owner's choice.
- Nearest mapping at a non-integer phase: the scale is always a whole number,
  so the mapping is exact.
