# Disassembler discovery: close the gaps the seed lists paper over

## Why

Every game repo carries a `config/seed_functions.json` of functions the
toolkit disassembler (`tools/disasm`) did not find on its own. Most entries
came from an `[ICALL] Failed to resolve VA` in a run, one at a time. A seed
fixes one address in one game; the shape that hid it stays, and the next game
pays for it again at run time. The tracker item re-assesses discovery against the
whole corpus (85 seeds over BLiNX 2, BLiNX 1, Shadow, Breakdown, Burnout 3,
Quantum Redshift, plus SSX 3's) and fixes the gaps in the shared layer.

A run without seeds finds 70 of the 85 today. The 15 misses fall into seven
shapes, each a heuristic that already exists but stops one step short
(classification table: `notes/ITEM/corpus.md`).

## What changes

- **Function ends (toolkit `functions.py`, `_find_function_end`).**
  - A `call; int3` past every branch target ends the body: the call does not
    return, and the walk no longer swallows the next function up to the next
    known start, and the immediate pass claims an address-taken body only up
    to that end, so a neighbour taken the same way stays free (pattern A:
    BLiNX 1 0xF9860 and 0xF98D0, Shadow 0x289970, BLiNX 2 0x2D702E).
  - A table stepped over with no branch past it ends the body, and
    `_table_after` takes a table behind a jump only across padding, never
    across real code (pattern B: Breakdown 0xB8000 and 0x11CB30).
- **Address-taken callbacks (`_pass_imm_ref_targets`).** A pointer stored by
  `mov dword ptr [mem], imm` may close through an indirect dispatch, using the
  escaping-body proof the data-table pass already uses (pattern C: BLiNX 1
  0xB1400 and 0xB8740).
- **Escapes into a trap (`_probes_as_escaping_body`).** A jump to int3
  padding that runs into a known start is an exit (pattern D: BLiNX 1
  0x5E540).
- **Table words in code sections (`_pass_data_ptr_targets`).** A target the
  sweep decoded out of phase, inside a gap, is realigned when it opens with a
  prologue and closes its CFG in the gap (pattern E: the XPP class-driver
  methods, BLiNX 2 0x366CBC, Shadow 0x423B38, Burnout 3 0x362D64).
- **Entries that fall into the next function.** A table word whose straight
  line runs into the next start shares that function's body as an alias
  (pattern F: the CRT x87 helpers, BLiNX 2 0x2DA624, Quantum Redshift
  0xFFFA0).
- **No-return calls with a register restore (`probes_as_callback_body`).**
  `call; pop reg...; int3` is the same trap exit as `call; int3` (pattern G:
  BLiNX 2 0x5E410).
- **Code behind a switch table is not a table (`_pass_data_ptr_targets`).**
  With B, the bytes after a trailing table sit in a gap until the
  follower pass names them, and the first data-pointer scan read their
  aligned immediates as table words, making aliases inside other
  functions (Breakdown, 21 of them). The scan now skips the code reached
  from a table's follower (pattern H, a guard for B rather than a seed).
- **Runtime flag (CLI).** `golden run`, `bench golden` and bench runs print
  one WARNING line naming every distinct `[ICALL] Failed to resolve VA` in
  the run's log, so a discovery gap shows up in the gate that hit it instead
  of in a later bug hunt.

Out of scope: removing seeds from the game repos (a follow-up per game once
the toolkit lands), and 0x100 / 0xFFFFFF00, which are not code.

## Impact

Toolkit `tools/disasm` only, plus one CLI check. Function ends move for
bodies that end in a no-return call or a trailing table, so the generated
code changes in every game; the per-game diff of the function set is
reviewed start by start before merge (design, Verification).
