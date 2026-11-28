## RENAMED Requirements

- FROM: `### Requirement: Opt-in run-ahead walker`
- TO: `### Requirement: Run-ahead walker on by default`

## MODIFIED Requirements

### Requirement: Run-ahead walker on by default
With `RECOMP_DEBUG=run_ahead` unset (and no game default), the walker SHALL run ahead at depth 64, except in the deterministic mode, where it SHALL stay off unless the key is set. With `run_ahead=0` or `=off`, it SHALL ack the KickOff flush only once it has executed everything submitted, as before. When it runs ahead, it SHALL do the following at top-level method headers about every 4 KB of a walk that executes:
- store DMA_GET, after settling the walk's reports;
- ack the flush while the title waits to submit and fewer than N segments are submitted past the walk;
- never ack while a flip is held.

#### Scenario: Default
- **WHEN** a game runs with no `run_ahead` key and no game default
- **THEN** the startup log says `run ahead: ... up to 64 segment(s)`, and BLiNX 1's stage 1-3 recording holds 30 fps on the Deck in stock

#### Scenario: Key off
- **WHEN** `RECOMP_DEBUG=run_ahead=0` is set, or the game's `RECOMP_ENV_GAME_DEFAULTS` gives `RUN_AHEAD` the value `"0"`
- **THEN** no checkpoint, notify or `run ahead` report line occurs, and the walk acks only when caught up

#### Scenario: Key on
- **WHEN** `RECOMP_DEBUG=run_ahead=64` is set (it wins over a game default of off) and BLiNX 2 runs `@stage1-2-barricade`
- **THEN** the title waits less at KickOff, and the goldens pass on Metal and D3D11

#### Scenario: Deterministic mode
- **WHEN** `RECOMP_DEBUG=deterministic` is set and `run_ahead` is not
- **THEN** the walker stays in lockstep, as before this change
