## ADDED Requirements

### Requirement: A mod is a package with a manifest
A mod SHALL be a folder, or a zip of one, holding `mod.toml` (schema 1),
its C sources and a README. The manifest SHALL name the mod's id, kind,
name, version, authors, licence, description, game, lowest mod API, the
names it uses and adds, the hook functions it needs and its sources; a
third-party package SHALL also name a homepage. The only kind built in
this version SHALL be `source`; other kinds SHALL be refused by name, so
later kinds keep the same manifest shape. A package SHALL hold only the
file types its format lists in their places (C under `src/`, text and TOML
docs, `examples/`, `tests/` with pytest files and fixtures) and SHALL hold
no CMake file, shell or batch script, Python outside `tests/`, binary or
game data. Neither the build nor adding a package SHALL run any file in
it.

#### Scenario: A source package
- **WHEN** a package with `kind = "source"` and valid fields is checked
- **THEN** the check passes and the package can enter a build

#### Scenario: A built-in-shaped package
- **WHEN** a package holding `examples/` with TOML and Markdown and `tests/` with pytest files is checked
- **THEN** the check passes

#### Scenario: A script in a package
- **WHEN** a package holds `build.sh`, or a `.py` file outside `tests/`
- **THEN** it is refused, naming the file

#### Scenario: A later kind
- **WHEN** a package says `kind = "wasm"`
- **THEN** it is refused with a line saying this CLI builds source packages only

#### Scenario: Game data in a package
- **WHEN** a package holds a file with an XBE header
- **THEN** it is refused, naming the file

### Requirement: Built-in mods are packages in the game repo
A game's own mods SHALL live as packages under `<game>/mods/<id>/` and
SHALL always be in the build, enabled per their manifest's default; a
player SHALL be able to switch one off but not leave it out.
Third-party packages SHALL live in a mods folder outside the game tree, so
a build with them leaves the game tree clean. A third-party package SHALL
NOT take a built-in's id.

#### Scenario: A third-party package and the clone
- **WHEN** a third-party package is added and the game is packaged
- **THEN** the game tree has no untracked or modified file from it, and the version has no `-dirty` part

#### Scenario: A package's hook entry on a game with a VA-only list
- **WHEN** a package with a `0x…` hook entry is built for a game whose own hook list has only VAs
- **THEN** the merged slot list is written under the build folder and the game's tracked hook file is unchanged

### Requirement: The registration table is generated
The build SHALL register the mods of its build set through a generated
table, in `(order, id)` order, compiled into the game target through the
toolkit's `xboxrecomp_mods()` CMake function. A game SHALL NOT keep a
hand-written mod table once its port is done. A build that does not go
through the CLI SHALL still register the game's built-in packages, from a
tracked generated table the game keeps current. The CLI's build-set
list SHALL follow the toolkit's list format, schema 1, and, since the
toolkit includes it as CMake code, SHALL hold only checked ids and
escaped paths and defines. With the enhancements layer off, the function
SHALL add nothing, the registration functions SHALL not exist, the game's
call to them SHALL be compiled out, and the game SHALL build and link
without mod code. A toolkit without the function SHALL stop the game's
configure with a message, never build without mods.

#### Scenario: A package added
- **WHEN** a package is added and the game is rebuilt
- **THEN** the generated table lists it in its order and no game source file changes

#### Scenario: A package not built for this release
- **WHEN** a package's accessor returns NULL on this release
- **THEN** the table skips it and the game runs without it

#### Scenario: An Xcode build
- **WHEN** the iPad app is configured with plain CMake under Xcode, with no CLI step
- **THEN** the built-in mods are compiled in and registered

#### Scenario: More than eight mods
- **WHEN** the build set holds nine packages
- **THEN** the generated table registers all nine

#### Scenario: No package at all
- **WHEN** a game's build set is empty
- **THEN** the generated table compiles with every C11 compiler the toolkit supports and registers nothing

#### Scenario: A built-in's slot missing
- **WHEN** the game is configured with a generated slot file that lacks a slot a built-in package requires, as from a CLI that does not merge packages
- **THEN** the configure stops, naming the mod and the function, instead of building a mod whose hook does nothing

#### Scenario: Enhancements off
- **WHEN** the game is configured with `-DXBOXRECOMP_ENHANCE=OFF`
- **THEN** it builds and links, no mod source is compiled, and the game's registration call sits under `XBR_HAVE_MOD_TABLE`, which is not defined

#### Scenario: A list with an awkward path
- **WHEN** the player's mods folder path holds a space, a quote, a `$` or a `;`
- **THEN** the generated list configures as written, and no part of the path runs as CMake code

### Requirement: Hook slots and names merge from the build set
The build's hook slots SHALL be the game's own entries plus each package's,
deduplicated by the address they resolve to. Two packages MAY hook one
function, but at most one of them SHALL declare a hook that may skip the
body there. The build's names SHALL be the game's rows plus each package's.
A package release row SHALL name only its own rows or the game's. The game
SHALL win over a third-party package: a third-party package that clashes
with the game or a built-in (a name, a hook the game's manual file owns, an
entry the slot checks refuse, an env row, a skipper) SHALL be left out with
its reason and the build SHALL go on. Between two third-party packages the
later in `(order, id)` SHALL be left out, naming both. A clash among the
game and its built-ins SHALL stop the build.

#### Scenario: Two spellings of one function
- **WHEN** the game hooks `0x0007C9D0` and a package hooks `name:demo_play_load` at the same address
- **THEN** the build has one slot there and reports the dedup

#### Scenario: A name clash between two third-party packages
- **WHEN** two third-party packages add `demo_select_stage` at different addresses
- **THEN** the later package is left out, the plan names both packages, and the build goes on

#### Scenario: A game update collides with a mod
- **WHEN** the game's manual file starts wrapping a function a third-party package hooks
- **THEN** that package is left out with the reason, and the build succeeds without it

#### Scenario: A package with seeds
- **WHEN** a package lists a function start in `[hooks] seeds` and hooks that function
- **THEN** the build's seed list includes it, the next build runs a full analyze, and the function gets a slot

#### Scenario: A hook entry the disassembly refuses
- **WHEN** a third-party package hooks a function that lies inside another one, which only the analysis can tell
- **THEN** the `hooks` stage leaves the package out with the reason before `recomp`, the generated code has none of its slots or names, and the build log and help report name it

#### Scenario: Two skippers on one function
- **WHEN** two packages both list one function in `[hooks] skip`
- **THEN** the later package is left out, naming both

### Requirement: Packages bring their own env rows on the shared table
A third-party package's env rows SHALL join the toolkit's env table on the
toolkit's `recomp_env` target, so the toolkit and the game agree on one
table, and SHALL be named under the package's id prefix. A missing
generated env header SHALL be a compile error. A built-in's env rows SHALL
stay in the game's own env header.

#### Scenario: A package's env row is known to the toolkit
- **WHEN** a third-party package declares an env row and its descriptor's setting names it
- **THEN** the toolkit accepts the descriptor and reads the row

### Requirement: Packages do not collide at link
A third-party package's exported symbols SHALL carry its id as a prefix,
and no exported symbol SHALL be defined by two packages or by a package
and the game. The compile check SHALL report either case before a build,
and a link failure SHALL be attributed to the package that defines the
symbol.

#### Scenario: Code that runs at start
- **WHEN** a third-party package's object has a constructor section
- **THEN** `mods check --compile` refuses it, and a build with it fails naming the package before the link

#### Scenario: The player's folders stay out of the exe
- **WHEN** a third-party package from a mods folder in the player's home is built in, with debug info
- **THEN** the built exe, its debug map and a PDB hold no byte of that folder's path; the build tree's own path may appear, as for any game source

#### Scenario: An unprefixed helper
- **WHEN** a third-party package `demo_shuffle` exports `state_init`
- **THEN** `mods check --compile` refuses it, naming the symbol

### Requirement: Packages default off and stay out of goldens
A third-party package SHALL default off, and a package whose manifest says
otherwise SHALL be refused. The runtime SHALL hold a third-party mod off,
not inited, unless the config turns it on, whatever its descriptor says.
Third-party packages SHALL need a toolkit that has this rule (mod API
14). A config enable line, the enable setting's env row, and a display
aspect of 4:3 for a setting that follows it SHALL win over the mod's
`mods.<id>` key. The game's Mods page SHALL write `mods.<id>` for a
third-party mod, `true` when switched on and the key removed when
switched off; its reset SHALL return a third-party mod to the defaults
file's `mods.<id>`, or off when it has none; and a third-party toggle
whose enable is forced SHALL follow and write only `mods.<id>`, never the
forced setting. A game that keeps hand-written mods beside packages SHALL
register both through the toolkit's merge, which sets the table and the
origins together. The `mods=`
token SHALL mark a running third-party mod. A golden SHALL refuse a run
with a third-party mod on, and SHALL refuse an exe whose build record lists
third-party packages unless told otherwise. A built-in package's golden
role SHALL be one of `inert`, `stock-at-1x` or `reference`. No built-in
package, `reference` or not, SHALL be removed or left out of a build; it
is only switched off.

#### Scenario: A third-party mod with an on-by-default descriptor
- **WHEN** a third-party package's C descriptor defaults its enable setting on, and the config does not mention the mod
- **THEN** the mod is not inited, and the token reads `mods=none`

#### Scenario: One key turns a third-party mod on
- **WHEN** the config sets `mods.demo_shuffle = true` and does not mention its enable setting, whose default is off
- **THEN** the mod is inited with its enable on, and the token reads `mods=demo_shuffle*`

#### Scenario: Switched in the game
- **WHEN** the player switches demo_shuffle on, then off, on the game's Mods page
- **THEN** the user config holds `mods.demo_shuffle = true`, then no `mods.demo_shuffle` key, and the mod is off at the next start

#### Scenario: Reset in the game
- **WHEN** the player picks "Reset everything" on the game's Mods page
- **THEN** every third-party mod the defaults file does not turn on is off

#### Scenario: A forced enable
- **WHEN** a third-party mod's enable setting is set by its env row
- **THEN** its toggle on the game's Mods page shows `mods.<id>`, switching it changes only `mods.<id>`, and Save writes only that key

#### Scenario: Hand-written mods beside packages
- **WHEN** a game registers its own hand-written mods and a third-party package through `xbr_mods_register_with`
- **THEN** one table in `(order, id)` order is registered, only the package is marked third-party, and it is off unless `mods.<id>` turns it on

#### Scenario: A third-party mod on in a golden
- **WHEN** a golden run's token reads `mods=demo_shuffle*`
- **THEN** the golden refuses the run

#### Scenario: Stock with built-ins
- **WHEN** BLiNX 1 is built with only its built-in packages at their defaults
- **THEN** the goldens pass unchanged on Metal and D3D11

### Requirement: The mod set is part of the build's identity
The version's options digest SHALL include the third-party packages' ids,
versions and content hashes, and SHALL be unchanged when there are none.
The bundle's `manifest.json` and the package plan SHALL list every package
in the build with its origin. The compile key SHALL include every
package's content.

#### Scenario: A mods-only change
- **WHEN** one third-party package is added to an otherwise unchanged build
- **THEN** the version differs from the base's, and an update to the base is not refused as the same version

#### Scenario: An edited package
- **WHEN** a package's source changes and nothing else does
- **THEN** the next build recompiles it instead of reusing the exe

### Requirement: The game owns the mod frame
The game SHALL call `xbox_mod_frame()` from its own code, not from a mod's
file, so leaving any package out of a build leaves the other mods running.

#### Scenario: A package left out of the build
- **WHEN** a fixture game whose frame entry is its own is built with one of two packages left out
- **THEN** the other package's frame callback still runs once per guest frame

#### Scenario: BLiNX 1's frame entry
- **WHEN** BLiNX 1's sources are checked
- **THEN** `xbox_mod_frame()` is called from the game's own code and from no package's source

### Requirement: The port keeps registration unchanged at every step
While a game's mods move into packages, each step SHALL register one table
holding every mod in the game's existing order, so every in-between build
registers what the pre-port build did.

#### Scenario: Half way through BLiNX 1's port
- **WHEN** wide is a package and model_colors is not yet
- **THEN** the exe's `mods=` token and enable lines equal the pre-port exe's, on the stock config and with all seven on
