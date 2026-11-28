## Decisions

**D1. Remove, don't keep one cloned.** The report offered "remove on
success, or keep one per target, cloned". The stage's game files are
already clones or hard links; what costs bytes is the program files and
a pack, and the next run rebuilds them in seconds. The patch base lives
in `.git/xbr/bundles/<target>/`, not the stage, so nothing later needs
it. Removal is the default; `--keep-stage` restores in-place reuse for a
developer who reruns often.

**D2. Where.** `package()` calls `drop_stage(stage)` after `wrap()`
returns and the hash cache is saved, so any exception before that point
(build, stage, wrap, prune) leaves the stage. It removes through
`clean._rmtree` (makes a disc copy's r-x folders writable first). A
removal that fails is a warning: the bundle is made. The stage's build
state record stays; its output check reports the payload gone, so the
run and `--plan` both say why the stage runs. `stage_payload` now makes
only the stage folder, not the payload, so that reason reads "is gone"
rather than "changed". A stage that reruns under its recorded key stages
the same bytes, so `--plan` judges the wrap by its basis as the real run
does: the bundle is reused and no wrap need is counted (only the stage's
512 MiB on the output volume).

On Windows a stage removal can fail on a read-only hard-linked game
file (the dump's own inode, linked into the payload). That is a warning
and the file stays: `_rmtree` never chmods it, because the mode belongs
to the shared inode and a chmod would change the dump's file too. The
next run's stage, or `xbr clean`, deals with what is left.

**D3. Only the package's own files.** The prune matches
`incr.bundle_patterns` / `patch_patterns` (`<app>-*-steamos.tar`,
`<app>-*-windows`, `<app>-*.dmg` and their `-patch-from-` forms). The
windows patch pattern ends in `*`, so it also matches a patch's
`--archive` zip, its record and a `.part`: `bundles_on_disk` takes only
finished folders for windows (a `.part` folder that
`wrap_windows_patch` writes into is skipped too), and the zip goes with
its folder as its extra. The
prune runs in `wrap()`'s `done()`, as the wrap finishes, before the
stage is removed and before this run's own record is written.

A pruned bundle's `<bundle>.package-record.json` goes with it only when
the record reached benchdb: a db in the `benchdb.toml` found from the
game, or this host's inbox (`BENCHDB_INBOX` and `BENCHDB_HOST`, or the
config's). Without either, the sidecar is the record's only copy, which
a later backfill of `dist/**/*.package-record.json` ingests, so it stays
(a few KB beside a deleted bundle). `records_reach_benchdb()` judges this
host's config at prune time, not where the old record landed when it was
written: a host that gained an inbox since may drop a sidecar that never
reached it. Accepted as low impact: the prune only takes bundles two
versions old, and their rows are usually in by then. Other files in `dist/` (another
game's bundle, `enhance/`, notes) are never touched; an `--out` outside
the game folder is never pruned. Each deletion is journaled
(`live.deletions`, kind `package-prune`), as before.

**D4. Per target, not per game.** "Two full installers per game" is read
per target: each target's installers are independent (a dmg is no
substitute for a SteamOS tar), so a Windows package never evicts the only
macOS dmg. Patches keep their own newest 2.

**D5. Opt-out.** `--keep-bundles all` (stored as 0) prunes nothing;
`N >= 1` keeps N; the default is 2.

**D6. Link the pack.** The stage is made afresh on every run, so
`stage_hud_pack` uses `incr._linker()`, as for the game files:
clonefile(2) on APFS, else a hard link (NTFS, ext4), else `shutil.copy2`
(another volume). A link is safe: `enhance hud` and `enhance textures
build` write the pack through `pack.write`, a temp file renamed over the
old one, never in place, and nothing writes into the staged pack. When
the pack is on another volume than the output folder, the disk check
counts its size in the stage need (`staged_pack_bytes`); for
`--keep-hud-pack` the plan passes the path it resolved (the pack store
or `dist/enhance/`). The manifest's
sha256 is computed from the source as before.
