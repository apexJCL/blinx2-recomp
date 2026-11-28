# Tasks

- [x] Toolkit: `XRTP_FLAG_DETILE_HEX`, v4 read, detile count;
      `docs/formats/texture-pack.md`
- [x] Toolkit: `textures.detile` option, env row, live opt bit, menu,
      log line; `docs/runtime/config.md`
- [x] Toolkit: `nv2a_hex` in HLSL and MSL, the `hex_tile` state, key bit
      0x20, the per-stage flag buffer (D3D11 b4, Metal buffer(3)), the
      TexEntry mark from the pack
- [x] Ctests: split texts (stock unchanged, variant has the branch), the
      hex math in C (`tests/hex_tile`), tex_pack v4
- [x] CLI: `detile` rule key, the gate (`detile.py`), the guard, the flag
      and v4 write and read, `--list`, the manifest, docs, changelog, tests
- [x] cat `docs/env.md`: `RECOMP_TEXTURES_DETILE`
- [x] Gates: Mac build, POSIX ctests, CLI pytest and ruff, cat pytest and
      ruff, build-all with the toolkit worktree
- [x] Stock goldens, option off: PC D3D11 and Mac Metal (both pass)
- [x] PC A/B, stage 1 or the beach, option on for a few rock and sand
      tiles: flips/s on and off, crops, the `tex_mag` spans of the marked
      hashes (stage1-enemies 49.3 off, 49.9 on; stage1-2 36.6 off, 36.1
      on; every marked hash drawn has a p90 span over 1.25 on one axis)
