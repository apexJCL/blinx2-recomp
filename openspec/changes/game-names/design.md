# Design

## D1: derived names are a file of their own, below every other

`<game> derive` writes `[pipeline] derived_symbols` (default
`config/symbols.derived.toml`), a symbol map the tool owns: never edited
by hand, rewritten by each run, `--check` fails when it is stale. The
pipeline reads it after the hand map, the port names, xdklib's file and
xbsdb's (`symbols.below`), so a derived row only names an address that
is still `sub_XXXXXXXX`. Promoting a row is moving it, with a source,
into the hand map; the next `derive` then leaves it out.

## D2: tiers

Each row has `tier = "exact" | "likely" | "guess"`.

| tier | meaning | examples |
|---|---|---|
| exact | follows from the bytes or the strings, no judgement | the function's own error string names it; one `jmp` to a named function; equal masked bytes in the other game |
| likely | strong evidence, not proof | a body 0.9 similar in the other game; most of a function's strings name one identifier; a small function whose only call is to a named one |
| guess | weak evidence | a 0.6 similar body in the other game |

A guess never reads as certain: its name ends in `_guess`, so every call
site in gen shows it, and its note (gen's doc block) starts with
`guess:`. A likely name has no suffix (its identity is near certain; a
modified copy of a function is still that function) but its note starts
with `likely:`. A name derived from another inherits the weaker of the
two tiers. The hand map may carry `tier` too (absent means exact); the
games' `test_symbols.py` accept it and require the `_guess` suffix on a
guess.

## D3: names keep their origin's spelling

A middleware name is the middleware's own identifier (`ADXT_Create`,
`mwSfdPause`, `cvFsOpen`), like the XDK names xdklib writes. Structural
names extend the named function's: `<name>_thunk`, `<name>_wrap`,
`<name>_at_<hex offset>` (a tail-jump entry inside it), `<table>_<index>`.
They are not under the hand map's subsystem prefixes; the game tests
check those only on the hand map.

### D3a: third-party code reads as third-party (batch 2)

CRI's ADX and Sofdec are linked whole into both games. A reader of gen
should see at once that a function is CRI's, not the game's, so the rule
is the CLI's `[[pipeline.middleware]]` table in `game.toml` (no
per-function rows, no per-game code):

- `prefix = "cri"`, `ranges` (function starts, end exclusive) and
  `sections` (BLiNX 2 PSFD*, BLiNX 1 PSGSFD*). Range ends sit on a
  function boundary: no function straddles one (a function whose `ret`
  is a tail-jump alias belongs wholly inside).
- `own`: CRI's name prefixes. A name that starts with one is CRI's own
  identifier and stays bare: `ADXT_Create`, `mwSfdStop`, `svm_unlock`,
  and derive's `ADXT_Create_thunk`. Never `cri_ADXT_Create` (the user,
  2026-12-25). The upper-case module prefixes are listed whole; the
  lower-case ones only as the exact stems CRI uses (`adxt_`, `adxm_`,
  `lsc_`, `svm_`, `mfci_`, `sfxcnv_`, `mwl_`, `mwsfcre_`, ...; of `sfx_`
  only `sfx_InitHn`), so a name of ours such as `sfx_volume` still
  needs the prefix.
- Our names in a range take `cri_` whatever they describe:
  `cri_snd_adx_vsync_server` in the hand map, derive's
  `cri_xapi_close_handle_wrap`. `cri_` never goes before an own name.
- A function nothing names there is `cri_XXXXXXXX` (the symbol stage
  writes it; no map holds one, and the CLI refuses a map name of that
  shape). `gen_diff --prefix cri` folds them back to `sub_`.
- Game code outside the ranges that only wraps a CRI call is game code
  and gets a game name (`snd_adx_channel_stop`, not `ADXT_Stop_wrap`).

The games' `test_symbols.py` read the table (ranges, and sections from
`analysis/disasm/functions.json` once analyze ran): a hand name in it is
an own name or `cri_`.

Provenance: only names come from outside. Two sources: the XBEs' own
strings (CRI's error messages quote the function's name), and the RE4
GameCube decomp's `config/G4BE08/symbols.txt`, which is CC0. Its
reconstructed CRI code and headers (`src`, `include`) are unlicensed and
are never read into or copied to any repo; no CRI code, header, struct
layout or whole string text lands here. A row says which source it used
(`xbe-string`, `re4-symbols-CC0`, `inferred`).

Tiers for dictionary matches (D2 applied): the dictionary is PowerPC
code of a newer CRI version, so a match is by order and structure, never
bytes. A name from dictionary order alone (or order plus inference) is
`likely` at best; `exact` needs a string in the function that names it
(alone, or with the dictionary agreeing). Xbox-only modules (mwSnd,
ADXXB, AIXP) have no dictionary counterpart: string names only.

## D4: the passes

- strings: a function whose strings name one API-shaped identifier
  (module prefix plus verb: `ADXT_Create`, `adxt_trap_entry`,
  `mwSfdPause`), with no other function naming it and no function
  already called that. A name followed by `return`, `failed` or
  `function`, or a COM method (`IDirectSoundBuffer_Lock`), is the callee
  that failed. A string in a tail-jump entry belongs to the body around
  it.
- thunk, alias, wrap, table: from a named function, as in D3.
- cross: the release matcher's pairs (CLI `match.py`, scored as
  `cross_match` scores them) plus a call-sequence pass: in a matched pair,
  the ordered callees are aligned with the paired ones as anchors, and
  equal runs of unpaired callees between anchors pair in order when
  `match.plausible` allows it. Only names that say what a function is
  cross (own names, strings, cross); structural ones are worked out again
  on the other side.
- Order: the two games sorted by label, so a run from either game writes
  the same rows for both.

## D5: what stays manual

Game logic with no strings and no named neighbour (most of `.text`) gets
names only from reading it. Those go in the hand map with a source; the
derive pass then carries each to the other game and to its thunks,
entries and wrappers.
