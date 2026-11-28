## 1. CLI (branch feat/upscaler-fallback off CLI main 054f86d, tip caf8c85)

- [x] 1.1 `UpscalerMissing(UpscalerError)` in `upscalers/base.py`, raised for a tool not found and a denoise twin not there; `Upscaler.ready()` (no-op) and `Command.ready()` for a `{model}` template with no model or a model path not there.
- [x] 1.2 `classes.treatment`: `class_upscaler` when a rule changes the upscaler.
- [x] 1.3 `build.upscalers_of(picked, config, strict)` returns `(picked, ups, fell)`: a missing rule upscaler becomes the class's, with `fell_back` in the treatment; refuses when strict, for a class's own upscaler, or for any other error. `fallback_notes` for the summary.
- [x] 1.4 `input_key` leaves `class_upscaler` out; `record_text` writes `fell_back` and each entry's `fell_back_from`.
- [x] 1.5 `build --no-fallback`; the wizard's `package --texture-preset` build falls back.
- [x] 1.6 Tests (`tests/test_enhance_fallback.py`): cat's portrait config with no plugin builds and names the fallen-back entries; the plugin with no model falls back; `--no-fallback` refuses; a missing class upscaler refuses; a plugin of another contract refuses; the fallen-back and real builds differ in record and key, either way round; the input key follows what ran.
- [x] 1.7 `docs/texture-pack.md`, `CHANGELOG.md`; pytest and ruff.

## 2. Follow-up

- [ ] 2.1 Move cat's `[cli]` pin past this change, then merge the tracker item (`feat/portrait-rule`).
