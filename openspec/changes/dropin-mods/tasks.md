## Drop-in mods

Worktrees and phases are in design.md's Execution plan. Toolkit work is off
`posix-host/portability`, CLI and wizard work off CLI `main`, game work off
blinx `main`. Games build against the local toolkit and CLI
(`XBOXRECOMP_DIR`, `XBOXRECOMP_CLI_DIR`) until a push round moves the pins.

Gates follow the 2026-12-02 policy (design.md, Execution plan): build on
the Mac, run on the PC; builds and goldens only for BLiNX 1, the game the
change is for; no per-merge build-all; each merge body names the gates the
release round covers. CLI squash merges use the noreply identity.

Runs and locks: Mac builds under `~/.recomp-mac.lock`, silent
(`SDL_AUDIODRIVER=dummy`). The Linux/Proton runs under `~/.recomp-run.lock`. Frame
dumps and A/B captures go to the PC (`D:\bench\scratch\dropin-mods-bench`)
when it is up on Windows; `df -h` before any Mac job over 1 GB. The full
POSIX ctest run needs about 7 GB: check the Mac's 40 GB floor first.
`bench integrate --golden` refuses a detached worktree: an agent runs
`bench build`, then `bench golden` or `bench run`, with the build-host
environment set. BLiNX 1 has no `golden.json` yet (1.5; design.md,
Execution plan).

## 0. Before P1

- [x] 0.1 The spike's slots: in `wt/dropin-spikecheck/blinx`, on a branch
  off blinx `spike/logic-mod-example` 999cb1e, run `blinx1 hooks` with the
  local CLI. `demo_play_load` (0x7C9D0) and `file_read_into` (0xDDC00)
  both pass `hooks.resolve`, or the refusal and its fix (seed or another
  hook point) are recorded in TASKS.md before P1a fixes the manifest.
  Done: both slots needed `[mods] no_st0 = ["name:demo_play_load",
  "name:file_read_into"]` (the x87 walk could not prove either returns no
  float; neither does), then both resolve (blinx `dropin/spikecheck`
  8222863). P1a's demo-shuffle manifest carries it as `[hooks] no_st0`
  (design.md D2, D16).

## 1. Toolkit (P0a, P0b)

- [x] 1.1 `translator.py`: `recomp_funcs.h` declares a wrapped function's
  wrapper name, not `sub_X_gen`, and skips the manual duplicate for wrapped
  addresses (D12 A). Gate: `pytest tools/recomp tools/disasm`.
- [x] 1.2 `translator.py`: the chunk and stub log lines say "Wrote" or
  "unchanged" from `write_if_changed`'s result (D12 C, the translator's
  side). Gate: pytest.
- [x] 1.3 `tools/recomp/test_gen_incremental.py` (the translator's own
  path, no symbols map): a second identical run changes no mtime; adding a
  wrapper changes only that function's chunk and leaves `recomp_funcs.h`
  byte-identical; removing it restores the bytes; the fixture chunks, a
  slot file in `hooks.slots_c` form and a stub `recomp_hook.h` compile and
  link. Gate: pytest.
- [x] 1.4 `tests/gen_incremental/`: a ctest that runs 1.3, SKIP 77 without
  a compiler (as `tests/lf_attrs`). Gate: `tests/posix_ctest.sh
  build/posix-ctest`, 0 FAIL.
- [x] 1.5 Regenerate BLiNX 1 with 1.1 and build on the Mac. BLiNX 1 has
  no `golden.json`, so instead of its goldens: the `gen/` diff limited to
  the expected files; every chunk's object byte-identical compiled
  against the old and the new header; Metal and D3D11 boot smoke runs,
  cited in the merge body. BLiNX 1 goldens are owed when `golden.json`
  exists. Targeted exception (the shared header changes every game's
  `gen/`): BLiNX 2 regenerated, Metal and D3D11 goldens, stated in the
  merge body. No build-all.
- [x] 1.6 Mod API v14 (v13 is `host_image` and `file_read`, from another
  change; v14 appends no member; branch `dropin/mod-api-13`):
  `xbox_mod_register_origins(const unsigned char *)` before
  `xbox_mod_register_table`; a third-party entry reads `mods.<id>` with a
  default of false (D11), and `mods.<id> = true` turns its enable setting
  on when no config enable line, env row or `display.aspect` at 4:3 sets
  it (D11, D8); the `mods=` token prints a third-party mod as `name*`.
  The game's Mods page writes `mods.<id>` for a third-party mod (`true`
  on, the key removed off), "Reset everything" returns it to the
  defaults file's `mods.<id>` or else off, and when the enable is forced
  the toggle follows `mods.<id>` (`xbox_mod_switched(i)`) and Save writes
  only that key (D11). `xbox_mod_register_merged()` and the inline
  `xbr_mods_register_with()` merge a game's own entries with the
  generated ones and register table and origins together (D5).
  Changelog row in
  `mod.h`. Gate: Mac build.
- [x] 1.7 `tests/mod_origin/`: a third-party mod with no config entry is
  not inited (with a descriptor whose enable defaults on, with one whose
  enable is LIVE and the menu on, and with no descriptor); `mods.<id> =
  true` starts it and shows `name*`, including one whose enable is an
  ENUM, LIVE, default off, with no enable line in the config; an enable
  line set off in the config wins over `mods.<id> = true`; off shows
  `none`; a table with no origins behaves and prints as API 12 did.
  Gate: ctest.
- [x] 1.8 `cmake/xboxrecomp_mods.cmake`: `xboxrecomp_mods(<target>)` reads
  `XBR_MODS_CMAKE`; without it falls back to the game's tracked
  `mods/xbr_mods.builtin.cmake` (`LIST`, `BUILTIN` and `SLOTS` are for
  tests); reads the list format, schema 1 (D5); with `XBOXRECOMP_ENHANCE`
  off does nothing, so `xbr_mods_register()` does not exist and the
  game's call sits under `#ifdef XBR_HAVE_MOD_TABLE`; adds the listed
  sources, per-source include dirs and defines, and `XBR_HAVE_MOD_TABLE`;
  when the list names an env header, adds its folder and
  `RECOMP_ENV_HAVE_MOD_KEYS` on `recomp_env` PUBLIC (D5, D7). Ships
  `src/enhance/xbr_mods.h` (`struct xbr_mod_entry`, the two prototypes).
  Packages, the generated table and the env header outside both the game
  tree and the build tree are copied into `<build>/xbr_mods/...` and
  compiled from there with `-ffile-prefix-map` (`mods/<id>`,
  `mods-gen`), so no byte of the mods folder's path reaches the exe, its
  debug map or a PDB. Checks at configure time that the slot file
  (`<game root>/src/recomp/gen/recomp_hook_slots.c` by default) has every
  slot the built-in table lists as required, and stops naming the mod and
  VA when one is missing (D5).
- [x] 1.9 `tests/mods_cmake/`: a fixture game target with two packages
  builds and registers both in order; with no `XBR_MODS_CMAKE` it uses
  the fixture's tracked built-in table; with `XBOXRECOMP_ENHANCE=OFF` it
  configures, builds and links with no mod code; with the frame entry in
  the fixture game, a build set without one package still runs the other
  package's `on_frame` once per frame; a generated table with no package
  (no `s_entries`) and one with nine packages both compile and register;
  a package source in a folder outside the game root leaves no byte of
  that folder's path in a `-g` built binary; a fixture built-in table that
  lists a slot missing from the slot file stops the configure. Gate:
  ctest.
- [x] 1.10 `tests/mod_hook_cost/`: ns per call for a direct call, a slot
  with no hook, a slot with a dormant hook, a slot with a running empty
  hook. Prints, never fails on a number. Gate: ctest.
- [x] 1.11 `docs/runtime/mods.md` and `mod-howto.md`: packages, the
  manifest, `xboxrecomp_mods()`, the list format (schema 1), the env
  slot, v14.
- [x] 1.12 `recomp_env.h`: a `RECOMP_ENV_MOD_KEYS(X)` slot after the
  game's keys, included under `RECOMP_ENV_HAVE_MOD_KEYS`, with `#error`
  when the define is set and the header is missing (D7).
- [x] 1.13 `tests/mod_env_rows/`: a fixture package's env row, added
  through `xboxrecomp_mods()`, is found by `env_id()` from `mod.c` (its
  descriptor is accepted) and `RENV_COUNT` is equal in a toolkit TU and a
  game TU. Gate: ctest.
- [x] 1.14 Gates: P0a per 1.1-1.5; P0b Mac build and ctests 1.7, 1.9,
  1.10, 1.13, no goldens. Review of each; squash merges P0a then P0b
  in a queued round.
- [ ] 1.15 Follow-up (D12 A, named slots): on a game with a symbol map, a
  slot on a function the map names renames it to `sub_X`, so the slot
  changes `recomp_funcs.h`, the dispatch table and its callers' chunks
  (BLiNX 2: 9 of 16 slots). Either the slot and its wrapper keep the
  generated name, or `apply_symbols` never names a VA the hook list holds.
  2.1 and 2.2's tests cover a named slot. Gates as 1.14's P0a.

## 2. CLI (P0c, P1a, appliers, P4's CLI part)

- [x] 2.1 `stage_recomp` writes `recomp_hook_slots.c` only when its bytes
  change (D12 B). Tests: a repeat run keeps its mtime without a symbols
  map; with a symbols map, `hooks` and `recomp` run twice change no
  mtime in `gen/`, and the CLI's log counts files changed after
  annotation (D12 C, the CLI's side).
- [x] 2.2 Per-stage input digests in the generation key (D12 D), in four
  groups (analysis, names, hooks, recomp): `package` runs `hooks` and
  `recomp` when only the hook inputs moved; `hooks` (when any `name:`
  entry exists) and `recomp` when only the port names or a release map
  moved; `recomp` alone for an edited symbol map or recomp's own inputs
  (the split, `spin_waits`, the manual file without slots, recomp
  extras); a full analyze for seeds, the Ghidra export, `names_hooks`
  scripts, `names` stage extras, a removed symbol map, `names.toml` when
  a seed file has rows by name, and a key format change. The CLI's own
  generation code is keyed in the hooks and recomp groups. Tests: a `[mods]`-only
  change plans `hooks` and `recomp`, not `disasm`; a names-only change
  plans `hooks` and `recomp`, not `names`; and, for a fixture and for
  BLiNX 1, `gen/` after a hooks-only and a names-only partial rerun is
  byte-identical to a full `analyze` and `recomp` of the same inputs.
  Each stage's argv is keyed in its own group (D12 D, the argv): a game
  gaining its first hook slot plans `hooks` and `recomp`, not a full
  analyze, and `gen/` with recomp given the scan path and no wraps is
  compared byte for byte with the manual-file path (identical on BLiNX 1,
  so the path choice stays and the key holds a placeholder for it).
  `GEN_KEY_VERSION` bumped.
- [x] 2.3 `--ccache` and `[build] ccache`: off by default,
  `CMAKE_C_COMPILER_LAUNCHER`, `CCACHE_DIR` in the build folder with a
  3 GB cap (cache and cap per build folder), `base_dir` a common parent
  of the game, the toolkit and the mods folder; `package`'s compile key
  includes the ccache state; the benchdb `ccache` column gets hits and
  misses. Test: off passes no launcher.
- [x] 2.4 `mods/manifest.py`: load and check `mod.toml` schema 1 (D2),
  with every refusal in D10. Tests: one fixture per refusal, one per
  refused file type and place (`.sh`, `.ps1`, `.bat`, `.cmake`,
  `CMakeLists.txt`, `.py` outside `tests/`), a third-party id equal to a
  built-in's, a third-party package without `homepage`, an
  `include_dirs` entry escaping the package, a `defines` entry that is
  not `NAME[=VALUE]`, a `git://` or `http://` URL, a built-in without
  `[mod] enable` while its descriptor has one, a folder with `.git/`
  (skipped, passes), and a built-in-shaped package with `examples/` and
  `tests/` that passes. `--compile`: an object with `.init_array` (or
  `__mod_init_func`) in a third-party package is refused, and the build
  fails naming it before the link.
- [x] 2.5 `mods/registry.py`: the mods folder (`--mods-dir`,
  `XBR_MODS_DIR`, default `<git-dir>/xbr/mods`), the folder recorded in
  `<git-dir>/xbr/mods-dir.toml` on first use and used by every later call
  (D3), `registry.toml` read/write, atomic, the `removed` state. Tests,
  including: after a call with `--mods-dir` set to a settings-folder
  `mods/`, a plain `mods list` in that clone lists the same packages; a
  fresh clone given the same folder lists the packages added before; a
  call naming another folder is refused without `--mods-dir-move`.
- [x] 2.6 `mods add` from a folder, a zip (no links, no escaping paths,
  size and count caps, game-data refusal) and a git URL with a ref (the
  commit recorded). Tests with fixture zips and a local bare repo.
- [x] 2.7 `mods list|show|remove|exclude|include|enable|disable|check|
  generate|new|update` with `--json` schema 1 (D8), `disable --unload`,
  `remove --purge-config`, `check --compile|--describe|--test`.
  `remove`, `exclude` and `include` on a built-in exit 1 with code
  `builtin` and the message of D8 (part of the game; `mods disable`,
  `--unload`; the reference look for model_colors). `list --json` and
  `check --json` carry `rebuild_cost: {class, stages, estimate_s}` (D9),
  the estimate from `build-logs/timings.json`, null before a run. A
  `LicenseRef-…` licence passes. Tests per verb, plus: each of the three
  refusals on a built-in; one fixture per cost class (sources only, env
  rows only, a hook entry, a `[[name]]` row, a seed); a build folder with
  and without timings.
- [x] 2.8 The user-config writer (D8): `mods.<id>` as a TOML boolean for
  third-party packages (no enable line: from API 14 the toolkit takes
  `true` as running, D11); a built-in's enable setting from its
  manifest's `[mod] enable`, typed by its kind (bool, or the enum's `on`
  and `off` strings), so it works before any build; no switch for an
  `aspect` setting; one line in `[mods]`, every
  other byte kept, atomic with `.bak`; data folder per target from
  `[data]`, and for `--target linux` the native install's root from
  `patch.linux_root`; an install with no `config.toml` gets its seed
  copied first. Tests on fixture configs (absent table, absent key,
  comments kept, a BOOL setting written as `true`, absent `config.toml`
  with a seed, a Linux host with both a `steamos` and a `linux` install).
- [x] 2.9 `mods.effective(G)`: the build set, order, hook union with VA
  dedup, the one-skipper rule, seeds, names union, sources, the slot-count
  warning (D4); the game wins over a third-party package, which is
  skipped with its reason (name clash, manual wrap, refused entry, second
  skipper, env clash, built-in id). Tests per rule, including two
  spellings of one VA, two skippers on one VA, a name clash between two
  third-party packages (the later skipped, both named), a third-party
  entry the game's manual file wraps (skipped, not an error). Two passes
  (D4): the static checks before any stage, `hooks.resolve` in the
  `hooks` stage; a package refused there leaves the hook and names
  unions before `recomp`, its seeds at the next build, and is named in
  the build log, the build record and the help report; the next build's
  static pass skips it while its inputs are unchanged. Tests: an entry
  inside another function is skipped in the `hooks` stage and `gen/`
  holds none of that package's slots or names.
- [x] 2.10 `names.sources` scans package sources; the guard scan reports a
  package's unguarded use. Test.
- [x] 2.11 Generated `xbr_mods.c` (`xbr_mods_entries()` and
  `xbr_mods_register()`, the body under `RECOMP_ENV_HAVE_ENHANCE_KEYS`,
  the origins call under `XBOX_MOD_API_VERSION >= 14`),
  `xbr_mods.cmake` in the toolkit's list format, schema 1 (D5: the
  contract in the toolkit's `docs/runtime/mods.md`; every package's four
  variables set; ids checked as C identifiers and paths and defines
  escaped, since the toolkit `include()`s the file as CMake code),
  `recomp_env_mods.h` for third-party `[[env]]` rows,
  write-if-changed, passed as `XBR_MODS_CMAKE` (D5, D7); `mods generate
  --builtin|--out`. Tests: the fixture game from 1.9 builds through the
  CLI, and the env-row fixture of 1.13 builds through the CLI; a mods
  folder whose path holds a space, a quote, a `$` and a `;` configures
  and builds.
- [x] 2.12 Identity: the third-party set in `options_digest`; `mods` in
  `manifest.json`, the plan's base and output, the bundle record's
  `modded`; package digests in `compile_inputs` (D11); `mods.skipped` and
  `mods.dropped` in the plan (D3, D4). Tests: no third-party package
  leaves the version and digest as today; one changes both; a mods-only
  change is not `same_version`; a base listing a third-party mod the set
  lacks gives `mods.dropped`.
- [x] 2.13 The build record `xbr_mods.json` beside the exe from `build`,
  `package` and `bench golden`; `golden` reads it and refuses third-party
  packages, and a `name*` token, without `--allow-user-mods` (marking the
  run non-reference); `bench golden` defaults to `--no-user-mods`. Tests.
- [x] 2.14 `shared_features` row for `xboxrecomp_mods()`. Test.
- [x] 2.15 Hooks json path: whenever the build set adds a package entry,
  the merged slot json goes under `<out>/hooks/` and the tracked
  `config/hook_functions.json` stays the game's input (D4.3). Test: a
  package with a `0x…` entry on a fixture game with a VA-only list leaves
  `git status --porcelain` empty.
- [ ] 2.16 Appliers (their own branch, design.md "Appliers"): `--json`
  result object and fixed exit codes for `install.sh patch`, `apply.exe`
  and `apply.command`; `--yes` keeps its meaning (the game-data warning);
  a test that `apply.command`'s `pgrep` check catches the game started
  from another path, and a launcher lock only if it does not. Tests: the
  existing applier tests plus the new mode.
- [x] 2.17 `docs/mods.md` (new), `docs/commands.md`, `docs/manifest.md`
  (merged `[mods]`; the wrong Linux patch line at `:316-317`),
  `docs/bundle.md` (Linux section, `mods` in `manifest.json`); the
  changelog says every existing build folder regenerates in full once
  after the update (the `GEN_KEY_VERSION` bump and P0a's `tools/`
  change, D12).
- [x] 2.18 P1a gates: `uv run pytest tests`, `uv run ruff check . && uv
  run ruff format --check .`; a BLiNX 1 package run with a fixture
  package, built on the Mac. That run exercises the slot and names merge
  and the identity (options digest, manifest, build record) only: BLiNX 1
  has no `xboxrecomp_mods()` call until 4.5, so the fixture's sources are
  not compiled into the exe there; the compile path is covered by 1.9
  and 2.11's fixture game. Review; squash merge with the noreply
  identity.
- [x] 2.19 P0c gates (2.1-2.3): pytest, ruff, 2.2's byte-identity test on
  BLiNX 1. Review; squash merge with the noreply identity, before
  P1a starts.
- [ ] 2.20 Appliers gates (2.16): applier tests, pytest, ruff.
  review; squash merge with the noreply identity, in the queued round
  with P3.
- [ ] 2.21 `install apply|rollback|status --json` over the appliers'
  result contract (D13), in P4 after 2.20 merged: `apply` takes a patch
  only and refuses a full bundle with `full_bundle`. Tests with fixture
  installs per platform, the native `linux` install included, and the
  game running and a full bundle.

## 3. Wizard (P3, P4)

- [ ] 3.1 `gamecfg`: the additive `mods` capability key; `wizard config`
  writes it when the game's CLI has `mods`. Tests: old config parses,
  new key read.
- [ ] 3.2 `runner`: `Mods`, `ParseMods`, `ModsList/Add/Set/Remove/
  Exclude`, `InstallApply/Rollback`, with fixtures in `runner/testdata/`.
  Tests.
- [ ] 3.3 `model`: `State.Mods`, the `--mods-dir` argv on every command,
  set to `mods/` in `hostinfo.SettingsDir(slug)` (D3), the switch keyed
  on the build target (`--target` for this computer's
  platform with an install, else `--seed`). Tests for Fresh and Update,
  for a host target and another device's target.
- [ ] 3.4 `pMods` page: cards with "in your installed game" (from the
  install's manifest) and "in the next build" (from the registry), origin,
  on/off and what the switch controls (third-party start, built-in
  enable, "follows the display aspect", the reference note), the
  can't-build and left-out reasons; drop zone routed from the window;
  folder, zip and git URL adds; the native-code dialog (way back first,
  no default, "stays in your game even while switched off"); "Leave out
  of the build"; remove confirm with "Also forget its settings"; details.
  Built-in cards: switch and details only, the "part of the game" line,
  the CLI's message shown on a `builtin` refusal. The slow-rebuild marks
  from `rebuild_cost` (one icon for `recomp`, a stronger one for
  `analyze`, none for `compile`) with their tooltips, the estimate or the
  rough figure (D14). Screen tests with stubbed seams, including a
  built-in card with no Remove or Leave out, one card per cost class, and
  a cost with no estimate.
- [ ] 3.5 Summary "Add-ons" row with `mods.skipped` and `mods.dropped`;
  the Changes page shows `base.mods`; the help report lists the build set
  and points a package's compile or link failure at its homepage; the
  failure page's "Build again without <mod>"; Start over keeps the mods
  folder. Tests.
- [ ] 3.6 The modded-disc copy says "a modified game disc" (D11); the
  Welcome downloads line under the `mods` capability (D10). Update
  `modcode_test.go` and the copy tests.
- [ ] 3.7 "Update this computer's game" tile, the plan with
  `--patch-from` the installed version, a refused plan shown with "Make a
  Fresh build instead", the Apply click with "Don't ask again", the
  `auto_apply` setting in `settings.json` (kept by Start over) and its
  "Apply updates automatically" box on Done, apply through `install
  apply`, result line, Undo after every apply, the cards re-read after
  apply and Undo, delete the patch bundle unless "Keep a copy" (D13,
  D14). On a Linux host with a `steamos` and a `linux` install, the tile
  names both. Tests per platform with stubbed runner, including
  `stub_abi` and half-size refusals; no apply before the click by
  default; an automatic apply after the box is ticked; untick restores
  the click; a game-data patch and a `mods.dropped` build wait for the
  click with auto apply on.
- [ ] 3.8 `docs/wizard.md`: the Mods page, the slow-rebuild marks, the
  update flow and automatic apply, where mods are kept (the settings
  folder per platform), the warning, the native Linux target.
- [ ] 3.9 P3 gates: `wizard/check.sh`, `xbr wizard check` (double build,
  equal sha256s, the `linux-x64` asset included), CLI pytest and ruff; a
  dev wizard on the Linux/Proton host builds the `linux` target once from a clean build
  folder (3.12; 6.7's window, `~/.recomp-run.lock`, the data drive).
  review; squash merge with the noreply identity in the queued round with
  the appliers (2.20).
- [ ] 3.10 P4 gates: the same, plus 2.21. Review; squash merge with
  the noreply identity.
- [ ] 3.11 A real update applied and rolled back through the wizard on
  the Mac (macOS), on native Windows, and on the Linux/Proton host for both its SteamOS
  and its native `linux` install, each in a window the user grants (6.7).
  Once with the Apply click and once with automatic apply.
- [ ] 3.12 The native Linux target (D18), in P3: `gamecfg.Targets` gains
  `linux`; `model.TargetLabels` its tile ("Linux, native (testing: a .tar
  with install.sh)"); the CLI's `[wizard] targets` check and `wizard
  config` accept it; the Platform page shows `doctor`'s blockers for it
  (no Docker, a Windows host) and the first-build note; Done hands over
  the tar and runs `install.sh --steam` on a Linux host; the update tile
  and the mod switch find the native install. Tests: gamecfg with and
  without `linux`; screen tests for a Linux host with and without Docker
  and for a Windows host; Done's hand-over line; CLI pytest for the
  config check.

## 4. BLiNX 1 (P1b, P2)

- [ ] 4.1 `game_mod_frame()` in `recomp_manual.c` calls `xbox_mod_frame()`
  from the `pad_poll_frame` wrapper; `draw_distance_frame()` goes (D6). A
  pytest checks that `xbox_mod_frame` is called from the game's code and
  from no package source.
- [ ] 4.2 soften onto `name:gfx_focus_composite`: pre and post hooks, the
  wrapper deleted in the same commit (D6). `test_soften.py` updated.
- [ ] 4.3 `packaging/macos/BLiNX1.in` copies `config.seed.toml` as BLiNX
  2's launcher does (D13).
- [ ] 4.4 P1b gates for 4.1-4.3: Mac build, `uv run pytest scripts`, ruff,
  Metal goldens on the Mac, D3D11 goldens and Proton runs on the PC.
  review; squash merge. Then the Windows exe and golden through `blinx1
  bench integrate --golden` with `XBOXRECOMP_DIR` and
  `XBOXRECOMP_CLI_DIR` set (PC build host when up on Windows, else the
  Mac under its lock).
- [ ] 4.5 First port commit: `CMakeLists.txt` calls
  `xboxrecomp_mods(blinx1_recomp)` under the `if(COMMAND ...)` guard
  (D5); `host_enhance_init` lists the mods not yet ported as
  `struct xbr_mod_entry` rows and registers them with
  `xbr_mods_register_with(own, n)` under `XBR_HAVE_MOD_TABLE`, which
  merges them with the generated entries by `(order, id)` and sets the
  origins in the same call (D5, D15); never a hand merge through
  `xbox_mod_register_table`, which would lose default-off; the tracked
  `mods/xbr_mods.builtin.*` and
  their pytest. Gate: the registration check (the `mods=` token and the
  enable lines equal the pre-port exe's, stock and all-on).
- [ ] 4.6 Port, one commit each, in this order: draw_distance,
  diag_clamp, speed_readout, stage_select, wide, model_colors, soften.
  Each moves one mod from the hand list into
  `mods/<id>/{mod.toml,src/,README.md,examples/,tests/}` (env rows stay
  in `recomp_env_game.h`), its test under `tests/`, and regenerates the
  built-in table. Each passes the registration check. After wide,
  model_colors and soften: Metal goldens on the Mac. The soften commit
  removes the hand list and the `xbr_mods_register_with()` call;
  `host_enhance_init` calls `xbr_mods_register()`.
- [ ] 4.7 `game.toml [mods] hook_functions` keeps the built-ins' entries
  through P2 (VA dedup makes them harmless on the new CLI, D4), so a
  build at the pinned CLI v0.24.0 with a local toolkit still gets their
  slots (D5). The push round that moves the `[cli]` pin empties it, and
  the slot list is then the packages' union. The tracked built-in table
  lists each built-in's required slots, and a game pytest fails when
  `gen/recomp_hook_slots.c` lacks one. `[golden] enhance_stock`
  unchanged.
- [ ] 4.8 Path-coupled checks (`main.c` registration, `mods[N]` size,
  "no wrapper on a slot") replaced by `mods check`; the pytest gate runs
  `scripts` and the built-ins' tests through `mods check --test` with
  the seven built-in ids named, never a bare `--test` that would reach
  third-party Python in a mods folder.
- [ ] 4.9 Per-mod on-state A/B on the PC, pre-port exe against post-port
  exe (D15), frames compared, verdicts in TASKS.md.
- [ ] 4.10 P2 gates at the tip: Mac build, pytest, ruff, Metal goldens on
  the Mac, D3D11 goldens and Proton runs on the PC, 4.9, 4.12.
  review; squash merge. Then the Windows exe and golden through `blinx1
  bench integrate --golden` with `XBOXRECOMP_DIR` and
  `XBOXRECOMP_CLI_DIR` set.
- [ ] 4.11 `docs/mods.md` (the frame contract, built-in packages),
  `docs/env.md` (rows unchanged; the packages' READMEs cite them),
  `docs/playing.md`, `docs/ipad.md` (the built-in table; `mods generate
  --out` and `-DXBR_MODS_CMAKE` for third-party mods).
- [ ] 4.12 iOS: an iOS-sysroot configure and build of `blinx1_recomp`
  (`docs/ipad.md`'s command without signing) with no `XBR_MODS_CMAKE`,
  showing the built-in table compiled in (the seven accessors linked).
- [ ] 4.13 After P3 merged: `game.toml [wizard] targets` gains `linux`
  (D18). Gates: `uv run pytest scripts`, ruff; no goldens (wizard config
  only).

## 5. The demo-shuffle package and docs (P5)

- [ ] 5.1 The orchestrator creates `mods-examples/blinx1-demo-shuffle/`
  with one initial commit as `carlos
  <4037632+apexJCL@users.noreply.github.com>`; the P5 agent works in
  `wt/dropin-docs/blinx1-demo-shuffle` on a branch. The spike's code
  (blinx 999cb1e) as a package with the manifest in design.md D2, README,
  the spike's logic tests (registration tests become `mods check`
  invariants). Authors, licence (`LicenseRef-pending`) and homepage
  (`example.invalid`) stay placeholders, and the README says credit and
  licence are pending: publication, credit and licence wait until the
  user has reached out to the outside developer, and no outreach is
  planned (D16). The repo gets no remote. Gate: `blinx1 mods check
  --test --compile`.
- [ ] 5.2 The spike's run (demo-shuffle-mod tasks section 3): both slots
  accepted, off gives `mods=none`, on cycles three demos, a sync verdict
  per TGS demo, `source=game` after a failed open, off mid-title. The
  stock check: `blinx1 golden --allow-user-mods` on the PC with the
  package built in and off; a non-reference pass against the stock
  references counts for acceptance.
- [ ] 5.3 E2E with a dev wizard on the Mac, on native Windows, and on
  the Linux/Proton host twice: the SteamOS target and the native `linux` target, in the
  windows of 6.7. Add from zip, folder and git URL; the card shows the
  `recomp` mark; build (expect `hooks` and `recomp`); apply in place;
  turn on; see it run; turn off with no build; remove; update again; roll
  back once. The Linux/Proton legs build in the wizard there (the Deck never
  compiles; it may only run a bundle built on the Linux/Proton host), on the data
  drive, under `~/.recomp-run.lock`. If the Linux/Proton host has no Docker that
  answers, stop and ask the user; never install one unasked. Acceptance
  stays open until all three PC legs are done.
- [ ] 5.4 The walkthrough (design.md D16 table, worked through the
  package) in the package's `docs/`, and as the rewrite of
  `notes/mods-wiki/blinx1-recomp-wiki/Modding-game-logic.md` (replacing
  its in-tree walkthrough and its "once it is merged" promise; no second
  page).
- [ ] 5.5 Wiki drafts in `notes/mods-wiki/` (D17):
  `xboxrecomp-cli-wiki/Changing-game-logic.md:437` and `:440` rewritten;
  `xboxrecomp-cli-wiki/Mod-hooks.md` covers `[hooks]` in `mod.toml`,
  `skip`, `seeds` and the merge; `Mods.md`, `Writing-a-mod.md` and
  `Mod-API-reference.md` describe packages, `mods new` and v14; the
  BLiNX 1 per-mod pages and `Mods.md` point at the packages. The drafts
  stay in `notes/` until the user's push round, with the usual audit.
- [ ] 5.6 Close the spike branch's in-tree mod: blinx
  `spike/logic-mod-example` is kept, not merged.
- [ ] 5.7 P5 gates and merges, per repo: pytest and ruff in each repo
  touched (toolkit docs, CLI docs, blinx docs); the package's tests and
  `mods check --compile`. A review per repo, the demo-shuffle repo
  included; squash merges (the CLI and demo-shuffle repos with the
  noreply identity).

## 6. Tracker, user decisions and other changes

- [ ] 6.1 The tracker item: this change answers the format. The orchestrator files
  the scripting question (enhancements-layer decision 4,
  mod-connectivity-layer D10) as its own tracker item, state parked, and
  links it from the tracker item (the user, 2026-12-03).
- [ ] 6.2 cli-namespaces: drop tasks 3.5 and 3.6 (superseded by `mods
  new` and `mods show --describe`), with a note in its design.
- [ ] 6.3 mod-framework: a note under D1 and D5 pointing here.
- [ ] 6.4 The tracker item closed (`name:` entries shipped in CLI 0d3866a).
- [ ] 6.5 Follow-ups filed: BLiNX 2 packages (library packages, `[deps]`,
  ordering, HUD table); the hookable-set spike, budget 2-3% median frame
  time on Metal and D3D11 (the user, 2026-12-03); API members for the
  direct reads; declared runtime caps in the manifest;
  publishing the demo-shuffle package, once the user has the outside
  developer's answer.
- [ ] 6.6 CLAUDE.md edits, agreed by the user on 2026-12-03, made by the
  orchestrator: third-party env rows under `RECOMP_<ID>`, documented in
  the package README (D7), and `mods-examples/` in the layout (D16).
- [ ] 6.7 Ask the user for a native-Windows window and a Linux/Proton window
  on the PC, and for permission to run on native Windows, before 3.9's
  the Linux/Proton host build, 3.11 and 5.3. The orchestrator never switches the PC's
  boot itself, with or without an answer (D16); it waits for the user to
  bring the PC up in the OS a leg needs.

## 7. Close

- [ ] 7.1 After each merge: notes to `notes/<name>/`, cited runs to
  `runs/dropin-mods/` with `cp -c`, the worktree removed through `benchdb
  plan` and `benchdb clean`, `cat/TASKS.md` updated.
