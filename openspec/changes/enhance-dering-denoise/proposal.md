## Why

The tracker item found that the dialog portraits (`mess_mix/face_*`, 128x128 DXT1) lose
their fur and gain a magenta fringe in the pack. Both come from the
world route, `realesr-general-x4v3` at 4x and Lanczos down to 3x:

- the model's built-in denoiser smooths the fur away;
- the model overshoots (rings) at the hard edge between the face and the pure
  green fill (36,255,41), and the Lanczos down-to-scale adds its own overshoot.
  Away from green means low G against R and B: magenta.

The spike (CLI `spike/ITEM-fur` 930ce7b, `notes/ITEM-fur/`) measured the fix:
`realesr-general-wdn-x4v3` (the same author's no-denoise variant of the same
network) keeps the fur, and a clamp of each output pixel to the source's 3x3
neighbourhood takes the ring share to 0 on every route.

## What Changes

CLI (`xbr enhance textures`), game-agnostic:

- **`dering = true`**, a new class and rule key, default false: after the
  upscaler and after the down-to-scale, each output pixel is clamped per
  channel to the min and max of the 3x3 neighbourhood of its source texel in
  the image the upscaler was given (padded, alpha split as sent).
- **`denoise = 0.0..1.0`**, a new `[upscaler.NAME]` key for the torch plugin:
  Real-ESRGAN's denoise strength, a weight blend (DNI) of the model
  (`realesr-general-x4v3`, weight `denoise`) and its no-denoise partner
  (`realesr-general-wdn-x4v3`, weight `1 - denoise`). The partner is the
  model's path with the name swapped, as Real-ESRGAN's own script does, or
  the local key `denoise_model`. The plugin gets `--blend` and
  `--blend-weight` (contract 1.1).
- **`[model.realesr-general-wdn-x4v3]`** in `presets.toml`: BSD-3-Clause,
  Real-ESRGAN release v0.2.5.0, native 4x.

Stock behaviour is unchanged: both keys are opt-in, and no game config sets
them in this change. The cat portrait rule is the tracker item.

## Capabilities

### New Capabilities
- None (`skip_specs: true`): two options on the existing texture-pack build.

### Modified Capabilities
- None.

## Impact

- CLI: `enhance/build.py` (the clamp in `Job.finish`), `enhance/dering.py`
  (new), `enhance/textures_cfg.py` (the keys), `upscalers/command.py` (the
  blend arguments, the partner's bytes in the input key), `presets.toml`,
  `plugins/torch` (the blend), `docs/texture-pack.md`, tests.
- A pack built with either key changes in bytes; one without is byte-identical.
- No runtime, renderer or recompilation change: no goldens.
