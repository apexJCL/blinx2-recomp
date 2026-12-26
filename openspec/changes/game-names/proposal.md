# Game names: derived names with confidence tiers for BLiNX 1 and 2

## Why

Every function is identified and stably named, but about 78% only by
address. The XDK side is mostly named (xdklib, xbsdb: 2,116 of 2,416
BLiNX 2 library functions, 2,109 of 2,487 BLiNX 1); the game's own code
and its middleware (CRI ADX, Sofdec) are not: BLiNX 2 has 738 of 9,442
`.text` functions named, BLiNX 1 312 of 7,593. Some of that code can be
named from facts the analysis already holds, and the two games share an
engine, so every name one learns can reach the other.

## What changes

- **CLI `derive_names` and `<game> derive [--peer DIR]`**: game-agnostic
  passes that name `sub_` functions from the analysis (middleware error
  strings, thunks, tail-jump entries, wrappers, named function tables) and
  from a second game of the same engine (the release matcher's pairs, both
  ways, plus a call-sequence pass for changed functions), run to a fixed
  point. Each row carries a tier: exact, likely or guess.
- **`[pipeline] derived_symbols`**: the file `derive` writes, read below
  every other names file (hand map, port names, xdklib, xbsdb), so a
  derived name only fills an address nothing else names.
- **The tier convention** (design D2), usable in the hand map too.
- **Name data**: `config/symbols.derived.toml` for both games, and a
  first batch of hand names checked against the code (HUD helpers and
  other string-evident functions).

## What does not change

Behaviour. Names change identifiers and comments in gen only; hooks,
seeds, slots and runtime tables stay keyed by address (`gen_diff`
renames-only, one Metal golden per game).
