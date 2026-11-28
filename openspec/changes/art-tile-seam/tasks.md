# Tasks

- [x] Confirm the cause on the pack tiles: wrap pad of y03's black far edge
      at the y01|y03 joint (proposal, figures from the showcase pack)
- [x] CLI: `seams.py` (family, candidate, neighbour, aprons), `edges.pad`
      aprons, `Job`/`make_job`/`needs_pad`, `Build._aprons`
- [x] CLI: `seams` row key, `docs/texture-pack.md`
- [x] CLI tests: family, pairing (plain, repeating, ambiguous refused), the
      apron's joint equals the whole picture's, the pad override, who takes
      part, the key, a build pads the joint and keeps the input key
- [x] Offline: the 16 stock tiles through Lanczos 3x, y01|y03|y04|y02 joints
- [x] CLI: drawn-2D requirement and the one-claim rule (whole-media scan)
- [x] Gates: CLI pytest and ruff
- [x] CLI: a tile with an apron keeps the guest's levels (PC: level 1 drew the line at RS1/RS2)
- [x] PC: gasyan mini packs (esrgen 3x) before and after; stage1-2 loading
      screen crops at RS1, RS2 and RS3 (joint column flat as stock)
- [x] CLI: batch backends (esrgen) finish an apron tile with its own treatment
- [x] Other tiled art: after the review's pairing rules no other BLiNX 2
      family takes an apron (the save frame, bubble and icon pack equals
      the stock-CLI build, sha f0716e89497b), so there is no second screen
      to change; the @story-hub run did not reach the save menu either
- [x] Review fixes: corners beside an apron (run on, diagonal tile), family
      tail from the name only, neither side picks elsewhere, clear texels
      equal, guest-sized chains take no apron, crowded families named,
      `--list` marks `seams?`, docs and changelog
- [x] PC: RS2 recheck of the loading screen after the corner fix
- [ ] Follow-up, after the cat CLI pin passes this change: a cat rule
      `[rule."dds/h_b2_gasyan_*"] seams = true`, so player builds without
      dumps pad the loading screen too (the pinned CLI refuses the key until
      then)
