## Why

A mod today is C linked into the game exe and listed by hand. BLiNX 1's
seven mods sit in a fixed `mods[8]` table in `blinx/src/main.c:1009-1035`,
their sources in `GAME_SOURCES` (`blinx/CMakeLists.txt:93-111`) and their
hook slots in `game.toml [mods] hook_functions` (`blinx/game.toml:153-167`).
Adding one means editing three game files. A player who builds through the
wizard cannot do that: the wizard refuses a clone with tracked changes
(`xboxrecomp-cli/wizard/internal/repo/ensure.go:165-170`), and untracked
files turn the build's version `-dirty` and its source `dev`
(`xboxrecomp-cli/src/xboxrecomp_cli/package/lib.py:305-330`, `:385-410`).

An outside developer wrote a mod by hand-editing `gen/` (the demo-shuffle
edit), because there was no other door. The user wants a proper one:
drop-in mods that players add, turn off and remove in the wizard, and an
update that patches the player's install in place instead of handing over
another installer.

The tracker item was opened to decide a drop-in format. This change answers its
format question for source mods. The scripting VM question moves to its
own tracker item, parked (D1).

## What Changes

- **Mod packages.** A mod is a folder or archive with a `mod.toml`
  manifest (schema 1) and its C sources, built by the player's own build
  against the same mod API. No runtime loader in this change. The manifest
  has a `kind` (`source` now) so a `.wasm` or native kind can come later
  with the same shape.
- **Built-in mods become packages** in the game repo (`blinx/mods/<id>/`),
  bundled and enabled per today's defaults. The registration table is
  generated from the build set, replacing the hand-written one. This
  reverses mod-framework D1's rejection of a root `mods/` tree, which that
  change deferred to the tracker item (`mod-framework/design.md:26`).
- **CLI `<game> mods`**: `list`, `add` (folder, zip, git URL), `remove`,
  `exclude`, `include`, `enable`, `disable`, `show`, `check`, `generate`,
  `new`, `update`. The CLI owns the
  registry, merges manifests into the build (hook slots, names, sources,
  env rows) and folds the mod set into the build's identity.
- **Toolkit**: a CMake function that adds the generated mod sources to the
  game target (and falls back to the game's tracked built-in table when
  no CLI ran, as on iOS); a slot for package env rows in the shared env
  table; mod API v14 adds the mod's origin, so a third-party mod stays
  off unless the config turns it on and the `mods=` token marks it (v13
  went to host images and file reads); the generator stops a hook-slot
  change on an unnamed function from recompiling all of `gen/`.
- **Wizard**: a Mods page (list with origin and state, add, enable,
  disable, remove, details, a warning that mods are native code from third
  parties, a mark on mods whose add or remove makes the next build slow),
  and an "Update this computer's game" flow that rebuilds incrementally
  and applies the update in place with backup and rollback, on an Apply
  click or, if the player chose so, automatically. Third-party mods live
  in the wizard's settings folder, so deleting the build folder keeps
  them. Built-ins are only switched off, never left out. The wizard gains
  the native Linux target. Installers stay for first installs. iOS is out
  of scope.
- **Incremental builds** are a prerequisite: one changed hook slot
  rebuilds two generated files, not 39; a stage reruns only when its own
  inputs move; ccache is an option, off by default.
- **Stock and goldens**: third-party mods default off, are counted in the
  `mods=` token with their origin, and goldens refuse them. Built-in
  default-on references keep their role (`model_colors`,
  `blinx/game.toml:169-173`).
- **Supersedes** `cli-namespaces`' `mod new` and `mod list` requirements
  (`cli-namespaces/specs/cli-mod/spec.md`): both move to `mods`. The rest
  of its `mod` namespace stands.

## Acceptance

- All seven BLiNX 1 mods (wide, model_colors, soften, draw_distance,
  stage_select, diag_clamp, speed_readout) ported to packages with the
  same behaviour: goldens unchanged on Metal and D3D11, and each mod's on
  state matching the pre-port exe. Each has a README and an example.
- The outside developer's demo-shuffle edit, packaged as an external
  third-party mod in a local repo and added through the wizard on each
  desktop platform (macOS, native Windows, and on Linux both the SteamOS
  target and the native `linux` target),
  with a walkthrough that maps XBE-patching knowledge (VAs, globals, code
  caves, calling conventions) to names, hooks and `guest_call`.
- The wiki drafts in `notes/mods-wiki/` updated to match.
- BLiNX 2 is a follow-up, not part of acceptance.

## Capabilities

### New Capabilities
- `mod-packages`: the package format, the merge into a build, the
  generated registration, built-in and third-party origins, stock rules.
- `cli-mods`: the `<game> mods` commands and the registry.
- `wizard-mods`: mod management in the wizard.
- `install-patch`: updating this computer's install in place from the
  wizard, through the CLI.

### Modified Capabilities
- `incremental-builds`: a hook-slot change recompiles only what it
  touches, a stage reruns only when its own inputs change, and the
  compile key covers mod packages.
- `packaging`: the generation key becomes one digest per stage input
  group, so generate reruns only the stages whose inputs moved; the
  version's options digest and `manifest.json` carry the mod set.
- `patch-installers`: the appliers gain a machine-readable result
  (`--json`, exit codes) beside their existing `--yes`.
- `build-wizard`: one added requirement, the native Linux target (D18).

`build-wizard`'s existing requirements and `entity-mod-api`'s stay as
they are:
the wizard's dump question does not fix its wording (the new wording is a
wizard-mods requirement), the Update path's "never falls back to a full
build silently" is what the update flow follows, and entity-mod-api's
`mods=none` stock rule holds unchanged (the `name*` form appears only with
a third-party mod on; it is a mod-packages requirement).

## Impact

- **Toolkit** (meant for upstream: the generator change and the CMake
  function are game-agnostic; the v14 origin call is small and appended):
  `tools/recomp/translator.py`, `cmake/`, `src/enhance/mod.{h,c}`, new
  ctests. Mac build, POSIX ctests, pytest.
- **CLI**: new `mods/` package, `main.py`, `package/` (identity, plan,
  manifest), `golden.py`, `pipeline.py` (stage staleness), the wizard.
  pytest, ruff, `wizard/check.sh`.
- **BLiNX 1**: `mods/<id>/` for the seven mods and the tracked built-in
  table; `main.c`, `CMakeLists.txt`, `recomp_manual.c` (game-owned frame
  entry, soften's wrapper gone), `game.toml`, `docs/ipad.md`, tests. The
  built-ins' env rows stay in `recomp_env_game.h` and `docs/env.md`.
- **What the game executes changes** in three places: the generator header
  (P0), soften moving onto a hook slot, and the seven mods' new build
  path. Goldens run on Metal (Mac) and D3D11 (PC native when up on
  Windows, else Proton through `blinx1 bench golden`), plus Proton runs.
  The CPU backend only has to keep building.
- **Backends**: no renderer change. Mods run the same code on every
  backend.
- **BLiNX 2**: builds unchanged against the new toolkit and CLI. The
  generator change gets a targeted BLiNX 2 regenerate and golden (P0a);
  the rest is the release round's sweep, per the 2026-12-02 gate policy.
  Its 13 mods move in a follow-up.
- **Legal**: packages carry no game data; the CLI refuses archives that
  look like it. The demo-shuffle package points the game at recordings
  already on the player's disc.
- **Tracker**: the tracker item (this change answers the format; the scripting
  question becomes its own parked item), the tracker item (`mods` vs `mod`),
  the tracker item (frame entry, partly), the tracker item (already shipped, to be closed).
