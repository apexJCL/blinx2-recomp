# `xbr disc run`: a game's disc image on demand, from the backups

## Why

Since 2026-11-08 disc images do not stay in the workspace once
`<game> import <iso> --check` passes (the user; disk assessment the tracker item,
report §1.7: 27 GB of images and archives on a Mac that keeps 80 GB free).
The backups are 7z files under `games/xbox` on the user's network storage.
Three things still read a disc image after the first import:
`import --check` / `--replace`, `cat/scripts/xemu_ref.py` (xemu reference
captures) and the wizard's end-to-end runs. Each would mean fetching the
archive by hand, unpacking it somewhere, remembering to delete it, and
trusting that the right disc came out. The tracker item asks for one command that
does that and cleans up after itself.

## What changes

- **CLI (`<game> disc run`, `<game> disc list`)**, game-agnostic, in
  `xboxrecomp-cli`:
  - `disc list` shows the backup source, the archives in it, the one this
    game picks and where a run would go. It writes nothing.
  - `disc run [--on pc|local] [--archive NAME] [--import check|replace]
    [-- CMD...]` unpacks the game's archive into a temp dir of its own,
    checks the image, runs the import or `CMD` with the image's path
    (`{disc}` in CMD, `$XBR_DISC` and the game's `[data] disc_env` names
    in its environment), then removes the temp dir, also on failure,
    Ctrl-C, SIGTERM and SIGHUP. With neither `--import` nor CMD it only
    checks the backup. An owner file in each temp dir lets a later run
    skip a live run's dir; any other leftover is named for benchdb,
    which alone deletes it.
- **Checks before any consumer runs:** exactly one disc image in the
  archive's listing (no archive inside it), before unpacking; 7-Zip's CRC
  test while unpacking; the XBE's title ID against
  `game.toml` `[xbe] title_id` (another game refuses by name, as import
  does); the XBE's sha256 and sections through `fingerprint` (a known dump
  passes, anything else is named, and only a different title refuses).
- **The PC by default.** `--on pc` (the default, `[disc] on`) runs the
  same command on the Windows PC over ssh, in the PC's game tree, with the
  PC's own view of the share, in a required `*-bench` scratch folder.
  `--import replace` there refuses (the tree is the bench build host's,
  under its lock). `--on local` (the Mac only when asked)
  first checks that the archive's unpacked size leaves the disk at or
  above the floor (`[disc] min_free_gb`, else `[disk] min_free_gb`, else
  80 GB) and refuses otherwise; a scratch folder inside the game, the
  workspace or a git tree refuses too.
- **Config, not code, for the location.** Everything that names the
  storage or the PC is in the workspace's private `benchdb.toml` under a
  new `[disc]` table (or `$XBR_DISC_SOURCE` / `--source`). The CLI has no
  default host, share or path: with none configured it refuses and says
  which key to set. Game constants stay in `game.toml`; the archive's file
  name is matched from the game's name and slug, or set per game in
  `[disc.archives]`.

Not in scope: copying to or from the storage, mounting it, keeping an
image (`--keep`), and deleting the ISOs now in the workspace (the user's
`!` step after each game's `import --check`, report §2 row 9).

## Verification

Tests on a fake source: a temp dir of 7z files made by the tests from a
tiny XDVDFS image (skipped when no 7-Zip is on PATH), plus plain `.iso`
copies, which need none. **The real storage and the PC leg are untested**:
the share is not mounted on the Mac and the PC was off on 2026-11-24. The
PC leg is covered by tests of the command it sends only, and a killed PC
run leaves its dir until `benchdb` cleans it.
