# Design: native Linux install

## D1. One installer, two runtimes

The native install shares `install_lib.py` with the steamos one, rendered
with `RUNTIME=native` (`linux.install_values`). Layout, hard-linked
versions, the renameat2 switch, prune, patches and the launch lock are the
same code, so a fix to one reaches both. What differs is gated on `NATIVE`:

- no umu-run search or download, no pinned Proton, no `state/runtime-update`
  and no prefix; `--fetch-umu`, `--umu-dir` and `--no-proton` are refused;
- the game exe is marked executable with the scripts (`EXECUTABLES`);
- `migrate` and `take-over-shortcut` exist only there.

Rejected: a second installer for linux. It would copy about 2000 lines that
already have their tests.

## D2. Where it installs

`~/Games/<App>-linux` (`data.steamos` + `-linux`; BLiNX 2:
`~/Games/BLiNX2-linux`), or `<SLUG>_LINUX_ROOT` / `--root`. The variable is
not the Proton install's `<SLUG>_ROOT`, so setting one never sends the other
installer into the wrong tree.

- **One target per root.** `check_target` compares the current version's
  manifest target with the bundle's and refuses before the launch lock, so
  another target's root gets no file at all.
- **Hand-unpacked bundles.** A root that holds only user folders
  (`hdd`, `config`, `logs`, `textures`) and hand-unpacked
  `<App>-<v>-linux/` product folders takes an install. The unpacked folders
  are left as they are and stay runnable. That is the Deck's state today:
  `~/Games/BLiNX2-linux/BLiNX2-20261113.1708-...-linux/`. The install's own
  `hdd/` is then the root's, not the unpacked folder's (an unpacked bundle
  without `BLINX2_ROOT` keeps its saves inside itself; those are not
  merged).
- **Shortcut name.** "<Name> (native)" when a Proton install of the game
  exists (the default root, or `--from`), so the two shortcuts tell apart.

## D3. Migration: copy only

Source: `--from DIR`, else `$<SLUG>_ROOT`, else the default Proton root. It
must be a steamos install of this game (`state/layout`, a current version,
a non-linux target) and not the native root itself.

- `hdd/`: copied whole, only into an empty (or absent) native `hdd/`. Two
  save sets are never merged file by file: a half-merged save is worse than
  either.
- `config/` (but `launch.env`) and `textures/`: each file the native root
  lacks. A native file always wins.
- `logs/`, `prefix/`, `state/`, versions: never.
- A free-space check (sizes + 64 MB) before the first copy. Each copy goes
  through a temporary name, so a stopped run leaves no half file, and
  keeps all-zero 1 MiB runs as holes: the hdd partition images are sparse
  (BLiNX 2 on the Deck: 5.3 GB of size in 392 MB of blocks).
- **Launch settings** come from the Proton `config/launch.env` and from
  the env part of every Steam shortcut that starts the Proton launcher, in
  that order (a later one wins). They are appended to the native
  `config/launch.env` under a `# From the Proton install at ...` line:
  - Proton's own keys (`PROTONPATH`, `GAMEID`, `STORE`, `PATH`,
    `WINEPREFIX`, `UMU_*`, `WINE*`, `PROTON_*`, `STEAM_COMPAT_*`, `LD_*`,
    `PRESSURE_VESSEL_*`) are left out;
  - `Z:/...` becomes `/...`; another drive letter is written commented
    out with the reason, and not again on the next migrate;
  - a path into the Proton root's `hdd/`, `config/`, `textures/`,
    `game_files/` or `logs/` points at the native root's;
  - a key the native file already sets keeps its value.
  Wrappers before `%command%` and arguments after it are named, not carried
  over (they would apply to the shortcut, which the player keeps).
- The first native install asks on a terminal when a Proton install exists
  and the native `hdd/` is empty; otherwise it names `./install.sh migrate`.
  `--no-migrate` skips the question.

## D4. Shortcut take-over

Opt-in only: `take-over-shortcut`, or `install --take-over-shortcut` (which
implies `--migrate`).

- **Steam must be closed.** Steam keeps the shortcuts in memory and
  rewrites `userdata/<id>/config/shortcuts.vdf` when it exits, so an edit
  under a running Steam is lost or clobbered. `pgrep -x steam` refuses,
  before an install starts.
- `shortcuts.vdf` is binary VDF. The parser keeps every value as it was
  (fixed-width values as raw bytes, key order), so writing it back changes
  only the edited strings. The file is copied to `.bak-<UTC stamp>` first
  and replaced by rename.
- For each shortcut whose `Exe` resolves to the Proton launcher:
  - `Exe`, `StartDir` and `icon` move to the native root, keeping Steam's
    quoting;
  - the env part of `LaunchOptions` is merged into `config/launch.env`
    (D3), then dropped; `%command%` and its arguments stay;
  - name, app id, tags and play time stay, so artwork, play time and the
    controller layout follow.
- If `config.vdf`'s `CompatToolMapping` forces a compatibility tool on that
  app id, the installer says to turn it off. It does not edit `config.vdf`.
- Preferred over this, and the default: `--steam`, which adds a new
  shortcut through `steamos-add-to-steam` while Steam runs.

## D5. launch.sh in an install

`versions/<v>/launch.sh` with `../../state/layout` takes `../..` as its
root. `BLINX2_ROOT` (the unpacked bundle's variable) does not move an
install's root: the installer owns it.

## D6. Started outside Steam

Steam's desktop layout applies to every pad while Steam runs; only a game
Steam starts (`SteamGameId`/`SteamAppId` set) gets the pad back. On a Deck
(`SteamDeck=1`, or the Jupiter/Galileo SMBIOS product names) with neither
variable set, the toolkit logs `[ENHANCE] warning: started outside
Steam ...` and shows two 12 s toast lines. `RECOMP_STEAM_HINT=0` (or
`off`/`false`/`no`) turns it off, `=1` (or `on`/`true`/`yes`) forces it. The CLI harness env sets `0`: a run started over ssh
has no app id.

Limits:

- umu sets `SteamAppId`/`SteamGameId` itself, so a Proton run outside Steam
  is not detected.
- Off a Deck the hint never shows. The case seen was the Deck's built-in
  controls; a PC pad under Steam Input may be remapped the same way, which
  is a follow-up if it turns up.

## D7. Review fixes

- The hdd copy lands in `hdd.migrate-partial/`, is fsynced, then renamed to
  `hdd/`. A leftover partial or `*.tmp-migrate` file means a stopped copy,
  and the next migrate redoes it.
- Migrate takes a non-blocking flock on the Proton tree's
  `state/launch.lock` and refuses while that game runs.
- The space check counts `st_blocks * 512` (lstat), so sparse hdd images
  count what they hold.
- The `.desktop` `Name=` written first stays; take-over writes the Steam
  shortcut's AppName into it.
- A link into the Proton root gets its content copied (a linked folder
  there is refused); other links stay links.
- `--take-over-shortcut` with no matching shortcut warns and adds one
  (`--steam`), checked before installing.
- Take-over strips only the leading env words from LaunchOptions and keeps
  the rest as written. A value with a line break is commented out; a value
  with `$` gets a note, since launch.env expands nothing.
