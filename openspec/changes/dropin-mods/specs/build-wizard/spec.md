## ADDED Requirements

### Requirement: The wizard offers the native Linux target
When the game packages the `linux` target and lists it for the wizard,
the Platform page SHALL offer it beside the SteamOS target, labelled as
the native build in testing, with SteamOS kept as the one to play with.
Whether this host can build it SHALL come from the CLI's checks, as for
every target, and a host that cannot SHALL see why. A finished `linux`
bundle SHALL be handed over with its install line, as the SteamOS bundle
is, and an installed native Linux game SHALL be found for updates and mod
switches.

#### Scenario: A Linux PC
- **WHEN** the wizard runs on a Linux PC with a Docker that answers
- **THEN** the Platform page offers both the SteamOS target and the native Linux target, and either builds

#### Scenario: No Docker
- **WHEN** the wizard runs on a Linux PC with no Docker
- **THEN** the native Linux target shows that its first build needs Docker, and the SteamOS target is unaffected

#### Scenario: A Windows PC
- **WHEN** the wizard runs on Windows
- **THEN** the native Linux target is shown as not buildable on this computer, with the CLI's reason

#### Scenario: A native Linux bundle built
- **WHEN** a `linux` build finishes on a Linux PC
- **THEN** Done hands over the bundle and runs `install.sh --steam` in a terminal, as for SteamOS
