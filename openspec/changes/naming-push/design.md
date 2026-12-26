# Design

## D1: names reach gen through the symbol map only

`[pipeline] symbols` (CLI docs/symbols.md) renames `sub_X` to the map's
name and adds the note to the doc block; nothing else in gen changes.
BLiNX 1 adds the key; its `names.toml` (docs/names.md) never touches gen,
so a name both files hold is listed in both, and
`scripts/test_symbols.py` fails when they disagree.

## D2: a wrong name is worse than sub_

Each harvested name cites the note it came from and was checked against
the function's gen body. Notes that only mention an address (a trace
line, "calls X") give no name.

## D3: cross-game confidence

`python -m xboxrecomp_cli.cross_match` runs the release matcher (`xboxrecomp_cli.match.Matcher`)
with BLiNX 2 as the reference and BLiNX 1 as the other release.

- high: masked bytes equal and the function at least 16 bytes, or a
  calls-pass pair whose masked similarity is >= 0.9 and whose size ratio
  is <= 1.25. Applied both ways, unless the target already has a name.
- medium: any other calls or order pair with similarity >= 0.6. Listed in
  `cross-match-review.md`, not applied.
- low: dropped.

A propagated entry's note is the donor's note, prefixed
`(BLiNX 2 match, <how>)`, and its source names the donor game and the item.

## D4: Ghidra projects are derived data

`naming_project.py --game-root DIR` copies the CLI ghidra stage's project
(`analysis/ghidra/project`, built by `<game> ghidra` when missing) to
`analysis/ghidra/naming/`, then imports each map. It is rebuilt from the
tracked maps at any time and never committed.

## D5: coverage seeds add bodies, not behaviour on known paths

`tools/translation_coverage` (toolkit) classifies every gap no function
covers. A gap that decodes as a whole function (at least 5 instructions
and 16 bytes, ending in ret, jmp or a call) becomes a seed. It has no
static caller, but a table may still reach it: the CRT's x87 math entries
(trig, log) are reached through CRT tables, so a seeded body may run where
the game used to miss dispatch. Every existing body stays as it was
(`gen_diff --functions`).

Leading MSVC alignment fillers (`8B FF`, `8D 49 00`, `8D 9B 00 00 00 00`,
`8D A4 24 00 00 00 00`, `90` runs) are padding, and a run of dwords into
the function before the gap is its switch jump table. `back_table` marks the whole gap as data once a table covers half of
it. That is conservative: code after a table goes unseeded (a missed
seed), never a table seeded as code. Before that rule,
BLiNX 2 0x000AEC0E and 0x002170B6 (each `8B FF` then case addresses into
the function before) were seeded as code; both seeds are gone.

Seeding a gap the analysis had split also starts functions at the shared
tails the CRT's x87 routines jump into. These mid-function entries exist
in the dispatch table now, so `recomp_lookup` resolves their VAs (a crash
frame or an indirect call there names a function):

| game | VA |
|---|---|
| BLiNX 2 | 0x002D6FF9, 0x002DA6C6, 0x002DA6E3 |
| BLiNX 1 | 0x00128869, 0x0012BA5E, 0x0012BA78, 0x0012BA7B |

## D6: suspect lifts are not translated

A lifted function with a RECOMP_UNIMPL on an opcode only data decodes to
(outsb, insd, arpl, bound, ...) is data read as code. The coverage report
lists RECOMP_UNIMPL sites per function and counts such functions as
suspect, not translated. BLiNX 2's two XGRPH ones, sub_0032F9F6 and
sub_00330162 (call-target detection, no callers, no prologue; 455 of 472
sites), are `"not_function": true` seeds, so analysis no longer starts a
function at either. That is only half of dropping them: sub_00330162's
bytes went into sub_0033006F's tail-jump alias span (0x0033006F to
0x0033131D). sub_0033006F's gen body is unchanged, but the coverage report
counts those ~4.5 KB as translated (a follow-up in tasks.md).

## D7: one reserved-name baseline, in the CLI

The host C library names a gen function must not take (`read`, `write`,
`close` off Windows; `fpclass`, `onexit` under MinGW) are the CLI's
`symbols.HOST_RESERVED`, refused by `reserved()` for the map and port
names alike; `symbol_entries()` checks the merged entries. BLiNX 1's copy
of cat's `host_reserved_names.py` is gone. cat's stays: it is the names
hook that renames clashing Ghidra names in functions.json, which runs on
the tools' Python and cannot import the CLI.
