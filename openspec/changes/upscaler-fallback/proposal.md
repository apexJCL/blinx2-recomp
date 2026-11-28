## Why

The tracker item gives the dialog portraits (`*mess_mix/face_*`) and the kao art
(`*_kao*`) their own upscaler in cat's tracked config:
`[upscaler.portrait]`, the torch plugin on `realesr-general-wdn-x4v3`, with
the model file in the machine's `enhance-textures.local.toml`. The CLI
resolves every upscaler the picked entries name before it reads a texture
(`build.upscalers_of`), so on a machine with no torch plugin, or with the
plugin but no local `[upscaler.portrait]` naming the model, a `world`, `all`,
custom or traced build is refused. Before the tracker item the same build ran with
Lanczos for the world. Players building through the wizard have no torch, so
the portrait rule cannot merge until such a build falls back (the tracker item
review, finding 2).

## What Changes

CLI (`xbr enhance textures build`), game-agnostic:

- **A rule's upscaler this machine lacks falls back to the entry's class
  upscaler**: the class's default or its `[class.NAME] upscaler`, the one
  `class_defaults` sized the scale from. Lacking means `UpscalerMissing`, a
  new subclass of `UpscalerError`: the tool or plugin is not installed, the
  template takes `{model}` and none is named, a model path is not there, or
  the denoise twin is not there. The rule's other keys (`dering`, `edges`,
  `scale`, `tone`) still apply.
- **The build says so**: one summary line per (rule's, class's) pair with the
  count and the reason; the record gets `fell_back = N`, counted over
  the entries the pack holds, and `fell_back_from = "NAME"` on each. A pack
  kept as current says when it is a fallen-back one.
- **Keys stay honest**: the entry's resolved treatment carries
  `upscaler = <class's>` and `fell_back = <rule's>`, so the input key and the
  rebuild key differ from the build that had the tool, either way round.
- **Still refused**: a class's own upscaler missing (nothing to fall back
  on); a tool that is here but wrong (another plugin contract, a bad
  parameter, a scale it cannot reach); an upscaler no table names (a typo,
  refused by config validation); and any missing upscaler under the new
  `build --no-fallback`.

## Capabilities

### New Capabilities
- None (`skip_specs: true`): a behaviour of the existing texture-pack build.

### Modified Capabilities
- None.

## Impact

- CLI: `enhance/build.py` (`upscalers_of`, `fallback_notes`, `input_key`,
  `record_text`), `enhance/classes.py` (`class_upscaler` in the treatment
  when a rule changes the upscaler), `enhance/textures.py`
  (`--no-fallback`), `upscalers/base.py` and `command.py`
  (`UpscalerMissing`, `Command.ready`), `package` (the wizard's build
  falls back), `docs/texture-pack.md`, `CHANGELOG.md`, tests.
- A build on a machine that has every upscaler is unchanged in bytes and in
  key: `class_upscaler` is left out of the input key.
- No runtime, renderer or recompilation change: no goldens.
- Unblocks the cat portrait rule (branch `feat/portrait-rule`) once
  cat's `[cli]` pin reaches this change.
