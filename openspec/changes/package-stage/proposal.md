## Why

The disk assessment (`notes/disk-assessment/report.md` 3.3)
found `dist/` holding about 15 GB on the Mac: every package run left its
`dist/.stage-<target>/` behind, a whole-game `hud.pack` sat in each stage
as a real copy (kuf: 7 GB), and the older installers' package records
stayed after their bundles went. CLAUDE.md step 5 asks by hand that
"package leaves no dist/.stage-*, and at most two full installers per game
stay in dist/". This change makes `xbr package` do it.

## What Changes

CLI (`xboxrecomp-cli`), game-agnostic:

- **The stage goes on success.** Once the bundle is made, `package`
  removes `OUT/.stage-<target>/`. The next run stages afresh (its stage
  check says `payload is gone`) and still keeps a bundle whose bytes did
  not change. `--keep-stage` (hidden until now, a no-op) keeps it, updated
  in place by the next run. A failed run keeps its stage for debugging.
- **The pack is cloned.** `--hud-pack` / `--texture-pack` go into the
  stage by clonefile on APFS, a plain copy elsewhere (the helper the game
  files already use, `package/lib.py` `copy_file`).
- **Two installers per target.** The existing prune (`prune_bundles`,
  newest 2 full bundles and 2 patches per target, only inside the game
  folder, only the package's own name patterns, after a successful wrap)
  now also removes a pruned bundle's `.package-record.json`.
  `--keep-bundles all` prunes nothing; the default stays 2.

## Impact

- A no-op rerun now restages (clones or hard links of the game files and
  the small program files; seconds) unless `--keep-stage`.
- No change to bundles, manifests, patch bases (`.git/xbr/bundles/`),
  the wizard or the games. No goldens (packaging).
