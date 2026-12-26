# Naming push: names for BLiNX 1 and 2 game code

## Why

The port map found 1.8% of BLiNX 2's game functions named and
0.1% of BLiNX 1's. About 265 more are written up in notes and specs but
never reached a symbol map, BLiNX 1 has no Ghidra project, and the two
games (one studio, one engine lineage) have never been matched against
each other. Names are the cheap first step of any deobfuscation or logic
port: every name lands in gen as the function's identifier, in
Ghidra, and in the notes.

## What changes

- **BLiNX 2 `config/symbols.toml`** gets the functions (and the globals)
  the notes describe, each checked against the disassembly, with the note
  as its source.
- **BLiNX 1 gets a symbol map**: `config/symbols.toml` and
  `[pipeline] symbols`, the same format and rules as BLiNX 2's
  (`scripts/test_symbols.py` ported), so its names reach gen too.
  `config/names.toml` stays the port-name source of the hand-written code;
  a test keeps the two in agreement where both name an address.
- **Toolkit `tools/ghidra_naming/naming_project.py`**: a reproducible
  Ghidra naming project per game (the CLI's `ghidra` stage import, plus the
  game's symbol maps imported with `ImportSymbolMap.java`, moved from cat
  to the toolkit and taught `names.toml`).
- **CLI `xboxrecomp_cli.cross_match`** (next to the release matcher it reuses): BLiNX 1 <-> 2 function
  matching on the CLI release matcher's masked bytes and call graph, with a
  confidence per pair. High-confidence names go into the other game's map
  (source `cross-match the tracker item`); medium ones are listed for review, never
  applied.
- **SDK signatures**: what `lib_port.py` needs (the XDK `.lib` files) and
  the legal ways to get it; no download from unofficial sources.

## What does not change

Behaviour. Names change identifiers and comments in gen only; hooks,
seeds, slots and runtime tables stay keyed by address. The gate shows the
gen diff is identifiers and comments only.
