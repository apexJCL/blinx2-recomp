# Native Linux install, migration from the Proton install, outside-Steam hint

## Why

The native Linux bundle (`blinx2 package linux`) runs where
it is unpacked: no versions, no patches, no rollback, no Steam shortcut.
The steamos (Proton) bundle has had all of that since the tracker item. Players on
a Deck already have a Proton install in `~/Games/BLiNX2` with their saves,
settings, texture packs and a Steam shortcut whose launch options carry
settings in Windows form (`RECOMP_TEXTURES_PACK=Z:/...` paths). Moving
to the native build by hand means copying folders, rewriting paths and
editing the shortcut.

On 2026-11-13 the user started the native build from a terminal in Desktop
Mode: Steam's desktop controller layout turned the pad into keys (D-pad =
arrows, A = Enter, B = Escape). Only a game Steam starts gets the pad
back. Nothing told the player why.

## What changes

- **CLI: one installer for both bundles.** `templates/steamos/install_lib.py`
  gains `RUNTIME` (`proton` or `native`). The linux bundle stages
  `install.sh`, `install_lib.py`, `running_game.py` and `icon.png` like the
  steamos one and gets the same commands: install, patch, rollback, status,
  list, uninstall, keep 3, `--steam` through `steamos-add-to-steam` with a
  .desktop entry. Native skips umu-run, Proton, the runtime update and the
  prefix. `package linux` makes patches (`<App>-<v>-linux-patch-from-<b>.tar`)
  like steamos.
- **Install location.** `~/Games/<App>-linux` (the Proton root plus
  `-linux`), `<SLUG>_LINUX_ROOT` to move it. Never the Proton root: a root
  holds one target, and an install into another target's root is refused
  before anything is written.
- **Migration** (`install --migrate`, `migrate`): copies, never moves, from
  the Proton install. Saves, settings, texture packs, launch settings
  translated to native paths. The Proton tree is only read and stays
  runnable.
- **Shortcut take-over** (`take-over-shortcut`, `install
  --take-over-shortcut`), opt-in: points the Proton install's Steam
  shortcut at the native install and moves its launch settings into
  `config/launch.env`. Refused while Steam runs; `shortcuts.vdf` is backed
  up first.
- **linux launch.sh** finds the install's root when it runs from
  `versions/<v>/`.
- **Toolkit: started outside Steam on a Deck.** A warning in the log and a
  12 s toast naming the cause and the fix. `RECOMP_STEAM_HINT=0` turns it
  off; the CLI's harness env sets it.
- **Docs**: the linux README part (CLI), `docs/env.md` and the toolkit's
  `docs/runtime/config.md`, the BLiNX 1 and 2 READMEs.

## Impact

- CLI: `package/{linux,steamos,patch,incr,__init__}.py`,
  `templates/steamos/install_lib.py`, `templates/linux/{launch.sh,README.part}`,
  `harness_log.py`, tests.
- Toolkit: `enhance_display.c`, `nv2a_overlay*`, `recomp_env.h`, tests,
  docs. Opt-out only on a Deck outside Steam; no change in harness runs or
  off a Deck.
- Games: none in code. The steamos bundle's installer gains the native
  branch, unused there (`RUNTIME=proton`).
