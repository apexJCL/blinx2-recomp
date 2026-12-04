## ADDED Requirements

### Requirement: The wizard manages mods through the CLI
When the game's config has the `mods` capability, the wizard SHALL show a
Mods page on both paths that lists every package, and every mod the
installed game holds, with its name, version, author, origin, whether it
is in the installed game (from the install's manifest) and whether it is
in the next build (from the registry) as two separate states, whether it
is on, and why it cannot build here or was left out. Every action SHALL be
a CLI `mods` command; the wizard SHALL NOT unpack, check or store mods
itself. The wizard SHALL keep third-party mods in `mods/` in its own
settings folder, passed to the CLI as the mods folder, so deleting or
changing the build folder keeps them. Without the capability the wizard
SHALL show today's steps.

#### Scenario: An older game release
- **WHEN** the wizard's config has no `mods` key
- **THEN** no Mods page appears

#### Scenario: The build folder deleted
- **WHEN** a player who added demo_shuffle deletes the build folder and runs the wizard again
- **THEN** the Mods page lists demo_shuffle as added, and the next build includes it

#### Scenario: After an undo
- **WHEN** the player undoes an update whose build added a mod
- **THEN** the card shows the mod as in the next build and not in the installed game

### Requirement: Adding a mod warns first
The wizard SHALL add a mod from a dropped or chosen folder or zip, or a git
URL, and SHALL first show a dialog saying mods are native code from third
parties built into the game, with no sandbox, and that the code stays in
the game while the mod is switched off, with the source and licence, the
way back first and no default button. Under the `mods` capability, the
Welcome page's downloads statement SHALL say that mods the player adds are
downloaded from where the player says and are not checked.

#### Scenario: A dropped zip
- **WHEN** a zip is dropped on the Mods page and the player confirms
- **THEN** the wizard runs `mods add` with it and lists the new mod as added from a zip, in the build, off

### Requirement: Off and on without a build
The wizard's switch SHALL write, through the CLI, the key that mod's start
reads into the config of this computer's install when the build's target
is this computer's platform and an install exists, and otherwise into the
seed, saying that the seed only sets a first install's defaults and that a
device which already has the game is switched from the game's Mods page.
It SHALL NOT start a build. A mod whose enable follows the display aspect
SHALL show that instead of a switch. Remove and add SHALL take effect at
the next build, and the Summary SHALL say what that build runs and which
packages it leaves out and why.

#### Scenario: A build for another device
- **WHEN** a player on a Mac builds the SteamOS target and switches a mod on
- **THEN** the line goes into the bundle's seed, not into the Mac's install config, and the switch says it applies on first install

#### Scenario: A mod not built yet
- **WHEN** the player adds demo_shuffle and switches it on before any build that includes it
- **THEN** the switch writes `mods.demo_shuffle = true` with no build and no "build first" refusal, and the mod runs once a build with it is installed

#### Scenario: wide
- **WHEN** the Mods page shows the wide mod
- **THEN** it says the mod follows the display aspect and offers no switch

#### Scenario: A slot added
- **WHEN** the player adds a mod that needs a new hook slot
- **THEN** the Summary lists the `hooks` and `recomp` stages and their estimate

### Requirement: Details show where a mod comes from
The details of a mod SHALL show its description, version, authors,
licence, homepage, source location (path, or URL and commit), content
hash, the hooks and names it adds, and its README.

#### Scenario: A git mod
- **WHEN** the player opens a mod added from git
- **THEN** the details show its URL and the commit it was added at

### Requirement: The words tell a modified disc from a mod
The question the wizard asks about a dump whose code differs from the
reference SHALL speak of a modified game disc, not of mods or modded code.

#### Scenario: A modified XBE
- **WHEN** the plan says the dump's code differs
- **THEN** the dialog says the game disc is modified and does not use the word mod alone

### Requirement: Help reports name the mods
A help report SHALL list the build set's ids, origins and content hashes,
and a compile or link failure in a third-party package SHALL point at that
package's homepage.

#### Scenario: A package fails to compile
- **WHEN** the build fails in demo_shuffle's source
- **THEN** the report names demo_shuffle and its homepage, not the game's repo

### Requirement: A failed mod does not block the game
When a build fails in a third-party package, the wizard SHALL name the
package and offer to build again without it, leaving it out of the build
without deleting it.

#### Scenario: Build again without the mod
- **WHEN** the build fails in demo_shuffle and the player picks "Build again without demo_shuffle"
- **THEN** the CLI excludes demo_shuffle, the same build runs again, and the mod stays listed as left out

### Requirement: Built-ins are switched off, never left out
A built-in mod's card SHALL offer its switch and its details only, with
no way to leave it out of the build or remove it, and SHALL say that it is
part of the game and is switched off to stop it. If the CLI refuses an
action on a built-in, the wizard SHALL show the CLI's message.

#### Scenario: A built-in card
- **WHEN** the Mods page shows draw_distance
- **THEN** the card has an on/off switch and Details, and no "Leave out of the build" or Remove

#### Scenario: model_colors
- **WHEN** the Mods page shows model_colors
- **THEN** its switch carries the note that it is part of the game's reference look, and there is no Remove

### Requirement: Mods that slow the next build are marked
The Mods page SHALL mark a package whose rebuild cost class, as the CLI
reports it, is `recomp` with one icon and one whose class is `analyze`
with a second, stronger icon, and SHALL mark a `compile` package with
none. Each mark SHALL have a tooltip saying why adding or removing the mod
slows the next build and roughly how much, from the CLI's stages and
estimate. The wizard SHALL take the class from the CLI and SHALL NOT work
it out from a manifest.

#### Scenario: A mod that adds a hook slot
- **WHEN** the Mods page lists demo_shuffle, whose CLI rebuild cost class is `recomp`
- **THEN** its card shows the slow-rebuild icon, and its tooltip says the game's code is regenerated, with the CLI's estimate

#### Scenario: A mod with seeds
- **WHEN** the CLI reports a package's rebuild cost class as `analyze`
- **THEN** its card shows the stronger icon, and its tooltip says the game is analysed again from the start, with the CLI's estimate

#### Scenario: A mod with sources only
- **WHEN** the CLI reports a package's rebuild cost class as `compile`
- **THEN** its card shows no slow-rebuild icon

#### Scenario: No estimate yet
- **WHEN** the CLI gives a `recomp` class with no estimate
- **THEN** the tooltip gives a rough figure instead of a number from this computer
