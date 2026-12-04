## ADDED Requirements

### Requirement: The appliers report a machine-readable result
`install.sh patch`, `apply.exe` and `apply.command` SHALL accept `--json`,
which SHALL make them print one result object (the applied and previous
versions, or a refusal code such as `running`, `base_mismatch`,
`verify_failed` or `game_data`) and never prompt, and SHALL exit with a
fixed code per refusal. `--yes` SHALL keep its meaning: it accepts the
game-data warning and nothing else.

#### Scenario: The game is running on a Mac
- **WHEN** `apply.command --json` runs while the game runs
- **THEN** nothing changes, the result's code is `running`, and the exit code is the one documented for it

#### Scenario: A patch that touches game data, without --yes
- **WHEN** `apply.exe --json` gets a patch that changes game files and no `--yes`
- **THEN** nothing changes and the result's code is `game_data`, with no prompt
