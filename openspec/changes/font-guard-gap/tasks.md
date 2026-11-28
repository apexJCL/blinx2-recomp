# Tasks

- [x] CLI: `atlas.guard` (the stock ink box, capped), `render(..., gap=)`,
      `hud.render_font` passes `font_gap`
- [x] CLI: manifest key `font_gap` (float, 0 or more), `docs/manifest.md`
- [x] CLI tests: the guard keeps the stock ink clearance (any cap) on an
      anti-aliased, noisy atlas; noise and fringe do not move it; ink at
      the slot edge keeps the slot; strict shrinks and names `font_gap`,
      0.5 keeps the fit atlas's N and M; `font_margin` without `font_gap`
      unchanged, with it cut by the guard; manifest default and error
- [x] cat `game.toml`: `font_gap`, with the reason
- [x] Gates: CLI pytest and ruff, cat pytest and ruff
- [x] PC D3D11 crops, RS2 and RS3: LOAD GAME names, the stage1-2 HUD
      counter and dialog (pairs with f, H, s, e), packs at `font_gap` 0,
      0.25, 0.5, 1 and none
