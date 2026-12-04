# Design: disassembler discovery gaps

## Method

`notes/ITEM/corpus.md` lists every seed with the reason the seedless run
missed it. The corpus run uses the toolkit `Disassembler` on each game's XBE
with the game's own `[pipeline]` options, once with and once without seeds,
and records every function start, end and detection method. A fix is done
when the seedless run finds the seed, and the function set diff against
today's is reviewed address by address.

## Patterns and fixes

| Pattern | Shape | Where it was refused | Fix |
|---|---|---|---|
| A | `call <no-return>; int3; pad`, then an address-taken function | `_find_function_end` walked on to the next known start; the imm pass saw the target "inside a function" | stop at an int3 right after a call when no branch target lies past it (the probe's no-return rule, mirrored) |
| B | a switch table with no branch past it, or a table behind real code after a jmp | the end walk stepped over the table and kept going | end the body at a table nothing branches past; `_table_after` accepts only padding between the jmp and the table |
| C | `mov [eax+6Ch], imm` installing a handler that is `movzx; jmp [ecx*4+T]` with T in .data | callback probe refuses the unmeasured table | escaping-body proof for field-store immediates only, and its one indirect tail is the scale-4 index dispatch `jmp [reg*4+disp]`; a far jump (FF /5) is never a tail (QRS 0x16BDD0, a WMA float table that decodes to `aad; leave; ...; jmp ptr [edi]`, was taken for a handler) |
| D | `test; je; jmp <int3 before a function>; ...; jmp <function>` | escape destination not a body | an escape to int3 padding that runs into a known start is a trap exit |
| E | XPP method table in the XPP section; target covered by an out-of-phase instruction | data-ptr pass needs the target in `engine.instructions` | realign with `decode_at(replace_overlaps=True)` in a gap, behind a prologue and a closed CFG |
| F | table word to `fstp st(0)` falling into the shared `fstp; fldz; ret` (a tail-jump target) | gap probe stops at the next start | alias with the next function's extent when the straight line reaches its start exactly and the whole closes |
| G | `call exit; pop esi; int3` | probe's no-return rule wants int3 right after the call | pops between the call and the int3 keep the rule, in the probe and in `_find_function_end` |
| H | (guard for B) the follower of a trailing table, still a gap at the first data-pointer scan | aligned immediates in it read as table words and became aliases inside other bodies (Breakdown 0x2C91C, from 0xD5300) | skip the bytes the follower's code reaches, up to the next start, through every prologue follower behind it and through the arms of their own switch tables (0xD0FB0's `call 0x101BA0` in a switch arm put 0x00030ADC at 0xD10C0: 13 bogus aliases) |

Each rule keeps the guard that made the old one safe: A and the B table rule
fire only past `max_target`, so a body's own branch targets stay inside; C
needs the field store, the one place a bare integer is not enough, and an
indexed dispatch; E needs a
prologue and a gap; F needs no control flow before the next start.

## SSX 3 0x213BE4 and 0x213C04

The orchestrator listed them under Burnout 3; they are SSX 3's, and are the
`TrailUpVec` arms of MSVC memcpy at 0x213A80, read with a negative index
(`jmp [ecx*4 + 0x213BDC]`). The misses are in the runs of 2026-10-25
(toolkit 6a4ca36) only. Today's generated code dispatches all five sites to
in-function labels and no later run logs them. Not a discovery gap.

## Runtime flag

`bench/checks.py` gains `icall_misses(log)` (distinct VAs and counts) and
`report_icall(log, out)`, which prints `WARNING icall: N unresolved VA(s): ...`
with addresses outside the XBE image marked `(not code)`. `golden run`,
`bench golden` and `bench` call it next to the memory line. It never changes
a verdict: a miss may be a game's own null pointer (0x100, 0xFFFFFF00), and
the gate's job is to make it visible. The line comes from the game's
`recomp_icall_fail_log`, a raw stderr write the quiet-logging flag does not
gate.

## Verification

- One pytest per pattern in `tools/disasm`.
- Corpus run: the seedless function set contains every seed, per game.
- Per game: the added and removed starts against today's, each reviewed; the
  counts and rejects go.
- `blinx2 analyze` and `recomp` diffs, the POSIX ctests, Mac builds of
  BLiNX 2 and BLiNX 1 against the toolkit branch, `blinx2 golden` on Metal,
  and the BLiNX 2 D3D11 golden on the PC.
