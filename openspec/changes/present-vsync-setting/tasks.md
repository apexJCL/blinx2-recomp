Worktrees: `wt/ITEM/xboxrecomp` (branch `ITEM/vsync-setting` off `posix-host/portability`), `wt/ITEM/cat` (same branch name, off `main`) and `wt/ITEM/xboxrecomp-cli` (`present-vsync`, off `main`).

## 1. Toolkit

- [x] 1.1 The mode, its setters and `nv2a_host_vsync_stock` in `nv2a_backend_common`.
- [x] 1.2 D3D11 backend, Win32 framebuffer, SDL renderer and Metal layer read it at each present.
- [x] 1.3 Read `present.vsync` in `xbox_enhance_init`, bind `RECOMP_PRESENT_VSYNC`, and update the env table's description.
- [x] 1.4 Add the menu row on the Render page.
- [x] 1.5 Tests:
  - `host_opts_live` covers the mode and the stock answers;
  - `enhance_menu` covers the row: live, revert, save, read back, the env forced and its older digits, and a code default;
  - the Render page checksum is re-pinned.
- [x] 1.6 Docs: `docs/runtime/config.md` (key, env, live class), `docs/reset-statics.md`, and the `enhance.h` key list.

## 2. CLI

- [x] 2.1 Add `vsync = "stock"` to the new-game `config.default.toml` template, and add the key to `tests/test_config_defaults.py`.
- [x] 2.2 Add `present.vsync` to `golden.py` `ENHANCE_STOCK`, with a test.

## 3. Game repo

- [x] 3.1 Update the `RECOMP_PRESENT_VSYNC` row in `docs/env.md`. It is a core row (the presenters read it without the layer), so it stays out of the enhance-only list.
- [x] 3.2 `packaging/config.default.toml` lists `vsync = "stock"`. BLiNX 1's own config needs the same line (filed apart).

## 3b. Review fixes

- [x] 3b.1 The SDL presenter's Metal arm only under `__APPLE__` (the Linux-native build); a renderer that refuses keeps its vsync and is not asked again until the value changes.
- [x] 3b.2 `xbox_host_is_deck()` (`enhance.h`, `enhance_host.c`): `SteamDeck=1` or the SMBIOS board, no SDL, callable before `xbox_enhance_init`. The overlay's display probe uses the same board check.
- [x] 3b.3 An env value other than a word or `1`/`0` still wins over the file: the mode stays stock and each presenter reads the env by its older rule.
- [x] 3b.4 The Win32 framebuffer present keeps its older rule for an empty value (on).
- [x] 3b.5 The D3D11 `on` double-pacing trade-off in the toolkit's config.md.

## 4. Gates

- [ ] 4.1 `tests/posix_ctest.sh build/posix-ctest`: 0 FAIL.
- [ ] 4.2 BLiNX 2 Mac build, then the Metal golden.
- [ ] 4.3 `TOOLKIT=<wt> sh notes/build-all.sh`.
- [ ] 4.4 D3D11 golden on the Linux/Proton host.
- [ ] 4.5 cat `uv run pytest scripts` and ruff. The CLI's pytest and ruff.

## 5. Follow-up (not here)

- QRS: the one-line Deck default in its own repo.
