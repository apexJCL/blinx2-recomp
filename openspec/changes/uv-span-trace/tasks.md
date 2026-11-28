# Tasks

- [x] Toolkit: span slots, `mag_span` in HLSL and MSL, vertex-path spans
      on D3D11 and Metal, fold, sidecar keys, `docs/formats/texture-dump.md`
- [x] Ctests: tex_dump (fold, decode, vertex path, sidecar), d3d8 HLSL and
      MSL split texts
- [x] CLI: spans in the inventory, `tiles` module, `inventory --tiles`,
      tests
- [x] cat `docs/env.md`: the `tex_mag` row names the span keys
- [x] Gates: POSIX ctests (162 pass, 0 FAIL), build-all with the toolkit
      worktree (6 legs pass), CLI pytest and ruff, cat pytest and ruff
- [x] PC D3D11: re-dump the four showcase scripts with the trace; counts by
      axis and the ranked tile list (644 of 8,587 entries traced; world 561:
      69 tile, 41 strip-u, 10 strip-v, 37 mixed, 404 once)
- [x] Report the answer on the item. A span over 1.25 confirms
      wrap. "Once" does not prove clamp: joints and floors tiled by
      geometry (one copy per quad) read once. Untraced world stays wrap.
