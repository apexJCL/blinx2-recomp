## ADDED Requirements

### Requirement: The mods commands
`<game> mods` SHALL offer `list`, `show`, `add`, `remove`, `exclude`,
`include`, `enable`, `disable`, `check`, `generate`, `new` and `update`,
each with `--json` (schema 1) where it reports. The CLI SHALL own the mods
folder and its registry; the wizard and the command line SHALL see the
same state. The first call in a clone that names a mods folder SHALL
record it, and later calls in that clone without one SHALL use it.
`mods new` and `mods show --describe` SHALL replace cli-namespaces'
`mod new` and `mod list`. `mods list --json` and `mods check --json` SHALL
give each package's rebuild cost: its class (`compile`, `recomp` when it
adds hook slots or names, `analyze` when it adds seeds), the stages that
class runs, and an estimate from this machine's own stage times, or none
before they have run here.

#### Scenario: The same state from both
- **WHEN** a package is added on the command line
- **THEN** `mods list --json` shows it to the wizard with its origin and source

#### Scenario: A hand-typed command in the wizard's clone
- **WHEN** the wizard has added a mod with `--mods-dir` set to `mods/` in its settings folder and the player runs `./blinx1 mods list` in the wizard's clone
- **THEN** the list shows that mod and names the folder it read

#### Scenario: A new build folder
- **WHEN** the player deletes the wizard's build folder and the wizard clones the game again
- **THEN** the wizard's first `mods` call records the same settings-folder mods folder for the new clone, and `mods list` shows the mods added before

#### Scenario: A package with seeds
- **WHEN** `mods list --json` lists a package with `[hooks] seeds`
- **THEN** its rebuild cost class is `analyze`, with the analyze and recomp stages

#### Scenario: A package with a hook slot and no seeds
- **WHEN** `mods check --json` checks a package with `[hooks] functions` and no seeds
- **THEN** its rebuild cost class is `recomp`, with the hooks and recomp stages

#### Scenario: No stage times yet
- **WHEN** `mods list --json` runs in a build folder whose stages have not run on this machine
- **THEN** each package's rebuild cost has its class and stages and no estimate

### Requirement: Adding a mod
`mods add` SHALL take a folder, a zip or a git URL with an optional ref,
copy, unpack or clone it into the mods folder, check it, and record its
origin, source, content hash and, for git, the commit. It SHALL refuse a
duplicate id unless told to replace, a built-in's id, a link or a path
escaping the folder, and anything the check refuses. It SHALL print that a
mod is native code from a third party.

#### Scenario: A zip with a link
- **WHEN** a zip holding a symlink is added
- **THEN** nothing is written and the link is named

#### Scenario: A plain-text URL
- **WHEN** `mods add git://example.org/mod.git` or an `http://` URL runs
- **THEN** it is refused, saying only https, ssh and file URLs are taken

#### Scenario: A git package
- **WHEN** a package is added from a git URL at a branch
- **THEN** the registry records the commit, and nothing fetches it again until `mods update`

### Requirement: Turning a mod on or off needs no build
`mods enable` and `mods disable` SHALL write the key the mod's start reads,
with the type the config file needs, and SHALL NOT start a build. For a
third-party package that key SHALL be `mods.<id>` as a boolean, which
alone turns the mod on; for a built-in it SHALL be the enable setting its
manifest names, typed by the kind the manifest gives, so neither needs a
built exe; a setting that follows the display aspect SHALL have no
switch.
`disable --unload` SHALL write `mods.<id> = false` for any mod. The writer
SHALL target the config of an install of the build's target on this
computer, or else a seed, keep every other byte of the file, keep a
backup, and, when the install has no config yet, start from the install's
seed.

#### Scenario: Off in the install
- **WHEN** `mods disable demo_shuffle --target macos` runs on a Mac with the game installed
- **THEN** the install's `config.toml` has `demo_shuffle = false` under `[mods]`, the rest of the file is unchanged, and no build runs

#### Scenario: A built-in with a BOOL enable
- **WHEN** `mods disable model_colors --target macos` runs
- **THEN** the line written is `"model_colors.enable" = false`, a TOML boolean

#### Scenario: Before the first build
- **WHEN** `mods enable stage_select --target macos` runs on a Mac whose build folder has never built the game
- **THEN** the enable line is written with the type its manifest gives, and nothing asks for a build first

#### Scenario: The native Linux install
- **WHEN** `mods enable demo_shuffle --target linux` runs on a Linux PC with the native bundle installed
- **THEN** the line goes into the config under that install's own root, and the Proton install's config is untouched

#### Scenario: Installed, never started
- **WHEN** `mods enable` targets a macOS install whose data folder has no `config.toml` yet
- **THEN** the new `config.toml` holds the install's seed options and the mod's line

### Requirement: Removing a mod
`mods remove` SHALL delete a third-party package. When this computer's
install holds the mod, it SHALL first switch it off there and keep the
registry row marked removed until an update without it applies; with
`--purge-config` it SHALL also drop the mod's keys from that config.
`mods exclude` and `mods include` SHALL take a third-party package out of
the build and back without deleting it. A built-in SHALL always be in the
build: `remove`, `exclude` and `include` SHALL refuse it, change nothing,
exit 1 and say that it is part of the game and how to switch it off
instead, with the code `builtin` in the JSON.

#### Scenario: A built-in
- **WHEN** `mods remove model_colors` runs
- **THEN** it is refused, saying model_colors is part of the game and its reference look, and how to switch it off

#### Scenario: Leaving out a built-in
- **WHEN** `mods exclude draw_distance --json` runs
- **THEN** nothing changes, the exit code is 1, the JSON's code is `builtin`, and the message names `mods disable draw_distance` and `--unload`

#### Scenario: A mod the installed game holds
- **WHEN** `mods remove demo_shuffle` runs and the Mac's installed game was built with it
- **THEN** the install's config has `demo_shuffle = false`, the package files are gone, and `mods list` shows it as removed until the next update applies

#### Scenario: A package that no longer builds
- **WHEN** `mods exclude demo_shuffle` runs after its compile failed
- **THEN** the next build leaves it out and the package stays in the mods folder

### Requirement: Static checks
`mods check` SHALL report, and exit 1 on, any manifest error, an API above
the toolkit's, a third-party package on a toolkit without the off-default
rule, another game, a hook or name conflict, two skippers on one function,
a third-party env row outside its prefix, a third-party package on by
default or without a homepage, a refused file type, and a name used
without its guard. With `--compile` it SHALL build every source against the
toolkit and the generated names header and check its exported symbols;
with `--describe` it SHALL compare each manifest's default with the built
exe's descriptor; with `--test` it SHALL run the package's tests with the
game, toolkit and CLI paths set.

#### Scenario: API too new
- **WHEN** a package needs mod API 13 and the game pins API 11
- **THEN** `mods check` says so and exits 1, and `package` leaves the package out with that reason

#### Scenario: A manifest that disagrees with its descriptor
- **WHEN** a built-in's manifest says `default = "off"` and the built exe's descriptor defaults its enable on
- **THEN** `mods check --describe` reports the difference and exits 1

### Requirement: Goldens run without third-party mods
`build`, `package` and `bench golden` SHALL write a build record beside the
exe listing the build set. `bench golden` SHALL build without third-party
packages by default. `golden` SHALL read the record and refuse an exe whose
build lists any third-party package unless told otherwise, marking such a
run non-reference.

#### Scenario: A modded exe
- **WHEN** a golden is asked to run an exe built with demo_shuffle
- **THEN** it refuses, unless `--allow-user-mods` is given

### Requirement: Applying an update from the CLI
`<game> install apply`, `rollback` and `status` SHALL run the platform's
applier on this computer's install, wait for it, and report the result as
JSON. `install apply` SHALL take a patch only.

#### Scenario: The game is running
- **WHEN** `install apply` runs while the game runs
- **THEN** nothing changes and the JSON says the game is running

#### Scenario: A full bundle
- **WHEN** `install apply` is given a full bundle
- **THEN** nothing changes and the JSON's code is `full_bundle`
