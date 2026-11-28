# Tasks

- [x] Toolkit: `nv2a_overlay_toast_for`, `nv2a_overlay_steam_hint_wanted`,
      `enhance_display_steam_hint`, `STEAM_APP_ID`/`STEAM_HINT` rows, docs,
      ctests (tests/overlay), stubs in the enhance.c tests
- [x] CLI: `RUNTIME` in install_lib.py; native skips umu, Proton, runtime
      update; exe executable
- [x] CLI: linux bundle stages the installer and icon; linux patches
- [x] CLI: native root (`<SLUG>_LINUX_ROOT`, `-linux`), target guard,
      adopting hand-unpacked bundles, "(native)" shortcut name
- [x] CLI: migrate (copy rules, launch.env translation, shortcut options)
- [x] CLI: binary VDF parse and dump, take-over-shortcut
- [x] CLI: linux launch.sh install root; README part; harness
      `RECOMP_STEAM_HINT=0`
- [x] CLI tests: tests/test_linux_install.py
- [x] cat: docs/env.md rows; README (BLiNX 2); blinx README (BLiNX 1)
- [x] Gates: CLI pytest + ruff, toolkit posix_ctest, Metal golden
      (BLiNX 2) once (attract, stage1, story pass)
- [x] Deck: native BLiNX 2 install with `--migrate` from `~/Games/BLiNX2`
      into a fresh root (`~/Games/BLiNX2-native`, since `~/Games/BLiNX2-linux`
      holds the user's hand-unpacked build), a Steam shortcut "BLiNX 2
      (native installer)"; takeover refused on a copy of shortcuts.vdf while
      Steam ran. Found and fixed: dense copies of the sparse hdd images.
