## 1. CLI (branch feat/texpack-exact-alpha off CLI main ed7cce0)

- [x] 1.1 `enhance/alpha.py`: `_taps` (the bilinear sample's two texels per output texel, by address mode), `exact_bounds`, `restore_exact`, `inexact` (the measure).
- [x] 1.2 `Job(exact=True)`: restore per tile after the crop, before `binary`; skipped for an opaque source; `exact alpha` timing row.
- [x] 1.3 `alpha_exact` class and rule key (boolean), passed by `make_job`, in the input key through the treatment, `--list` shows `alpha_exact=false`, the record writes `alpha_exact = false` per entry (`PackEntry.alpha_exact`).
- [x] 1.4 `enhance preview`: the render key holds `alpha_exact`; the window job carries the flag.
- [x] 1.5 `docs/texture-pack.md`, CHANGELOG `[Unreleased]`.
- [x] 1.6 `tests/test_enhance_exact_alpha.py`: taps, hard cutout under a filmy model, soft glow, alpha 0 with colour, DXT1 through BC3, mips, binary after, wrap, the wheel case (whole and cells, no binary), the key, opaque.
- [x] 1.8 `inventory.inherit_planes`: an unnamed exact palette entry of its plane's size takes the plane's file origins (`plane_origins`) for class, language, font atlas, `world` exclusion and rules (`classes._named_by`); run at inventory build and on loading an older inventory (build, `--list`, estimate, package plan); tests: class and rules, `hash:` rule, language skip, font, `world` list, named or other size, through `inventory.build`.
- [x] 1.9 Review fixes: recolour probes `restore_flat` (the plane path and the exact path agree, tested); an opaque source comes back at 255; tests for mirror, a partial edge cell sheet, an NPOT image through the shrink; no tracker refs in code.
- [x] 1.7 Gates: `uv run pytest tests` (less `test_wizard.py::test_steamos_install_seeds_once`), ruff check and format.

## 2. Proof

- [x] 2.1 Before/after counts over the AM, BLiNX 1 and BLiNX 2 packs (`runs/texpack-exact-alpha/measure/`).
- [x] 2.2 AM wheel entries rebuilt with no `binary` (with `cells`, and whole as before 6a75c95), patched into the split pack, Civic hub crop on Metal.
- [x] 2.3 A soft-edged texture keeps its gradient (crop and counts).

## 3. Follow-up

- [ ] 3.1 AM `config/enhance-textures.toml`: drop `alpha = "binary"` from the wheel rules once the CLI pin has this change (the tracker item's branch).
- [ ] 3.2 Rebuild the packs at the next pack round; the AM HUD band (runs/am-hud) re-checked with it.
