## 1. CLI (branch feat/dering off CLI main 4740c36, tip 5a5a2de)

- [x] 1.1 `enhance/dering.py`: the 3x3 min/max of an RGBA image and the clamp of an image at a whole scale.
- [x] 1.2 `dering` row key (class and rule tables), validated, in `--list`; `Job.finish` clamps after `_down`.
- [x] 1.3 `denoise` in `[upscaler.NAME]` (0..1, torch plugin only), `denoise_model` local key; `--blend`/`--blend-weight` on the plugin's argv; the partner's sha256 in the input key; the record shows `denoise`.
- [x] 1.4 Plugin: `--blend`/`--blend-weight`/`--blend-expected-sha256` and the worker's `blend`/`blend_weight`/`blend_expected_sha256`, contract 1.1, version 0.2.0, report `blend_sha256` and `blend_weight`. CLI: one `blend()` helper for the argv and `serve.Worker`'s load head; `blend_sha256`/`blend_weight` kept in the record from both; tracked `denoise_sha256` key.
- [x] 1.7 Review fixes: the clamp sits inside `_down`, before `extend_colour` in native alpha mode; tests for the worker's load head, the twin's hash, the record, the rebuild key, split mode with alpha and with cells, and native alpha.
- [x] 1.5 `[model.realesr-general-wdn-x4v3]` in presets.toml.
- [x] 1.6 `docs/texture-pack.md`; unit tests (clamp, keys, argv, plugin blend); pytest and ruff.

## 2. Showcase

- [x] 2.1 Stage 1-2 dialog crop (`story-dialog`, flip 1700, RS3 1920x1440 PC D3D11): a pack whose `face_*`/`*kao*` entries use wdn + dering through a local config rule, bloom on and `RECOMP_GLOW=off`, WebPs and captions in `runs/ITEM-dering/showcase/`.

## 3. Follow-up

- [ ] 3.1 The tracker item: the cat portrait rule in `config/enhance-textures.toml`.
