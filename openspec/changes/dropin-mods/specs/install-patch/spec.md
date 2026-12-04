## ADDED Requirements

### Requirement: The wizard updates this computer's install in place
When the plan reports an install for the host's platform, the wizard SHALL
offer to update it. That flow SHALL take the install as the base with a
strict plan (`--patch-from` the installed version), build incrementally,
apply the patch through the CLI, wait for the result and show it. On a
Linux host with both a SteamOS (Proton) and a native Linux install, the
player SHALL pick which one to update. When no patch is possible, it
SHALL show the reason and offer a Fresh build, as the Update path does,
and SHALL NOT apply a full bundle through the patch flow. Saves, config
and texture packs SHALL be kept. A full installer SHALL still be made for
a first install and for other devices.

#### Scenario: A mod added on Windows
- **WHEN** the player adds a mod and updates this computer's game on Windows
- **THEN** only the exe and changed runtime files are applied to a new version, `current.txt` moves to it, and the data folder is untouched

#### Scenario: No patch possible
- **WHEN** the installed version cannot take a patch from this build (a stub ABI change, or a patch not under half the full bundle)
- **THEN** the wizard shows that reason and "Make a Fresh build instead", and nothing is applied

#### Scenario: Two installs on a Linux PC
- **WHEN** a Linux PC has the game installed through both the SteamOS bundle and the native Linux bundle
- **THEN** the update tile names both, and the update patches only the one the player picks

#### Scenario: Nothing installed
- **WHEN** the plan reports no install on this computer
- **THEN** the update tile is not shown and a Fresh build makes an installer

### Requirement: The player chooses when an update applies
After a successful build the wizard SHALL wait for the player's Apply
click before changing the installed game, and SHALL offer a "Don't ask
again" box beside it. Once that box is ticked, later updates SHALL apply
right after a successful build without a click, and the wizard SHALL say
so and let the player turn it back off. A patch that writes or deletes
game files, or a build that leaves out a mod the installed game holds,
SHALL still wait for the click. Undo SHALL be offered after every apply.

#### Scenario: The default
- **WHEN** an update build succeeds and the player has never ticked "Don't ask again"
- **THEN** nothing is applied until the player clicks Apply, and after the apply Undo is offered

#### Scenario: Don't ask again
- **WHEN** the player ticks "Don't ask again" and clicks Apply, and later makes another update
- **THEN** the later update is applied as soon as its build succeeds, Done says it was applied automatically, and Undo is offered

#### Scenario: Turning it back off
- **WHEN** the player unticks "Apply updates automatically" on Done
- **THEN** the next update waits for the Apply click again

#### Scenario: A patch that writes game files
- **WHEN** automatic apply is on and the patch would write or delete game files
- **THEN** the wizard waits for the Apply click and shows the game-data warning first

### Requirement: An applied update can be undone
After an update the wizard SHALL offer to undo it through the CLI's
rollback, which SHALL return the install to the previous version.

#### Scenario: Undo on macOS
- **WHEN** the player undoes an update on a Mac
- **THEN** the previous app is back and the next start runs the earlier version

### Requirement: Each platform refuses while the game runs
Applying or undoing an update SHALL refuse while the game is running, on
Windows, SteamOS, Linux and macOS, and the refusal SHALL reach the wizard
as a result code, not a prompt.

#### Scenario: macOS with the game open
- **WHEN** an update is applied while the game runs on a Mac
- **THEN** nothing changes and the wizard says to quit the game first

### Requirement: macOS updates are sealed
On macOS the updated app SHALL be signed on the build machine and verified
with `codesign --verify --deep --strict` before it replaces the installed
app.

#### Scenario: A broken seal
- **WHEN** the patched copy fails the codesign check
- **THEN** the installed app is left as it was and the failure is reported

### Requirement: No patch bundle piles up
After a good apply the wizard SHALL delete the patch bundle and keep its
record, unless the player asked to keep a copy.

#### Scenario: Three updates in a row
- **WHEN** the player updates this computer three times
- **THEN** no patch bundle is left in the output folder

### Requirement: iOS is not patched
The update flow SHALL NOT be offered for iOS, which has no CLI bundle or
patch target. The built-in mods SHALL still build there from the game's
tracked built-in table, and third-party mods through a table the CLI
generates for a hand configure.

#### Scenario: An iPad build
- **WHEN** a developer configures and builds the iPad app with plain CMake under Xcode, with no CLI step
- **THEN** the built-in mods are compiled in, and no update flow is offered

#### Scenario: A third-party mod on an iPad
- **WHEN** a developer runs `blinx1 mods generate --out DIR` and configures with `-DXBR_MODS_CMAKE=DIR/xbr_mods.cmake`
- **THEN** the third-party package is compiled in beside the built-ins
