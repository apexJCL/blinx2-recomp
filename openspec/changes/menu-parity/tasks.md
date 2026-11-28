# Tasks

- [x] Toolkit: Back+L3 in the `menu.open` defaults and F3 in the `overlay.stats` defaults;
      docs/runtime/config.md, enhance_menu.h, the recomp_env MENU row
- [x] Toolkit ctest `input_actions` test_default_sources: defaults with no
      `[input.actions]`, a lone Back or L3 passes, the held pair opens
      once and is masked, F3 toggles the strip; enhance_menu expectations
      and the Controls page pin follow (mod capture uses Back+R3)
- [x] CLI: template blocks, `config_defaults.menu_warnings`, doctor
      `menu:` warnings, tests
- [x] Games: the seven `config.default.toml` match the template; cat's
      test_config_default accepts either toolkit; cat docs/env.md
- [ ] Gates: Mac build, POSIX ctests, CLI and game pytest + ruff,
      build-all GAMES=all, BLiNX 2 goldens (D3D11 on the Linux/Proton host, Metal)
- [ ] After the push round moves every pin past this toolkit: games may drop the
      written-out lines (follow-up)
