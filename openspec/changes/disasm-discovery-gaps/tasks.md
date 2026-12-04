# Tasks

- [x] Corpus run with and without seeds, every game; classification in
      `notes/ITEM/corpus.md`, summary on the tracker item
- [x] A: `call; int3` ends a body past every branch target; the imm pass
      claims a body only to its measured end
- [x] B: trailing table ends a body; `_table_after` only across padding
- [x] C: field-store immediates take the escaping-body proof
- [x] D: escape into int3 padding before a known start is a trap exit
- [x] E: realign an out-of-phase table target in a gap behind a prologue
- [x] F: a table entry that falls into the next start shares its body
- [x] G: `call; pop...; int3` is a no-return exit in the callback probe
- [x] H: the data-pointer scan skips code behind a trailing table
- [x] One pytest per pattern
- [x] Review fixes: C takes only the indexed dispatch, never FF /5; H walks
      every follower and its switch arms; the end walk's `call; int3` stop
      steps over pops; negative tests for C, E, F and the end walk
- [x] Seedless corpus run finds every seed; function-set diff reviewed per game
- [x] CLI: `report_icall` in golden run, bench golden and bench, with tests
- [ ] Gates: disasm and recomp pytest, POSIX ctests, analyze/recomp diff,
      Mac builds of BLiNX 2 and BLiNX 1, `blinx2 golden` Metal, PC D3D11
      golden
- [ ] Follow-up per game: drop the seeds the toolkit now finds
