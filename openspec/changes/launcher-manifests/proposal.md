# Launcher manifests: RecompLauncher and DecompBuddy listings from game.toml

## Why

Two launchers now list recompilations: RecompLauncher (recomplauncher.com)
and DecompBuddy. Both read a small JSON file. RecompLauncher reads
`recomplauncher.json` from the top of each release archive, and DecompBuddy
reads `.decompbuddy.json` from the repo root. Listing our games there brings
players to the build wizard without a hand-written page per game. The rule
"shared layer first" (CLAUDE.md) means the CLI writes both files from
game.toml, the same way `.recomp.json` is written from `[public.recomp]`.
No game keeps a copy by hand (epic the tracker item).

## What changes

- **game.toml:** two optional tables, in the CLI's SPEC, its `xbr new`
  template and `docs/manifest.md`. A game without them still gets both
  files, made from defaults.
  - `[wizard.launcher]`: `label`, `help`, and `[[wizard.launcher.dumps]]`
    (`name`, `size`, `crc32`, taken from Redump). Without dumps there is no
    "verified" badge. The CLI never invents a CRC.
  - `[public.decompbuddy]`: `title`, `description`, `art`, `install_notes`,
    `discord`, `video`. Empty means the default or "left out".
- **`.decompbuddy.json`:**
  - `public export` writes it into every export tree, like `.recomp.json`.
    It is checked against DecompBuddy's rules (lengths, plain text, https,
    Discord and YouTube hosts, `art` a file in the tree) and by the export's
    pattern and `!fail` checks.
  - `public decompbuddy` prints it, writes it (history mode) or checks a
    file.
- **`recomplauncher.json`:**
  - `wizard launcher` prints it or checks a file.
  - `wizard build` puts it at the top of all three archives: beside the
    `.exe`, beside the `.app`, and in the Linux tarball. The input is the
    player's XISO or extracted folder, checked for `default.xbe`.
  - `prepare` and `start` name the wizard binary with headless flags. That
    is phase 2 (below), so `wizard build` embeds the file only once the
    CLI's `launcher.WIZARD_HEADLESS` is true. Until then, no release ships
    a manifest that names flags the wizard does not have.
- **The macOS archive name:** `<slug>-wizard-<tag>-macos.zip` becomes
  `-macos-arm64.zip`.
  - RecompLauncher picks a release file by its OS and CPU words. Our games
    target Apple silicon only (README: "Mac (Apple silicon)").
  - The wizard's update check compares tags through the releases API and
    never matches asset names, so the rename does not affect it.
- **doctor:** a game with `[public]` but no `[public.decompbuddy]`, or a
  public wizard with no `[wizard.launcher]` dumps, gets a note.

### Phase 2 (this change specs it; a later branch builds it)

The wizard gains a headless mode, so the same binary is RecompLauncher's
`prepare` and `start` programs:

- `--prepare --game=<path> --data <dir>` builds with no window and prints
  `progress` lines. A wrong disc gets `wrong-input game <reason>`.
- `--play --data <dir>` starts the built game.

Then `WIZARD_HEADLESS` turns on. Phase 2 is Go work in `wizard/`, and its
gates are `wizard/check.sh`.

## Not in scope

- Submitting anything to either site, and any push, tag or release.
- Per-game values (Redump CRCs, descriptions, art, links) in the game
  repos. Those are follow-ups for each game.
- An AppImage for the Linux wizard. The guide asks for a tarball and an
  AppImage, and the tarball alone installs. This is a follow-up.
- RecompLauncher `settings` from `[[wizard.option]]` (phase 3).
- SSX 3 and other private games: the generator works for them, but they
  have no public release to list.
