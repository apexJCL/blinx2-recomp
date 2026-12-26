# Design

## D1: what counts as code

A gap is code when a linear sweep decodes every byte, meets no opcode
only data decodes to, and ends in ret or jmp. It may also end in a call
(a noreturn call) or run on into the next function's start. A last
instruction may end in a zero byte the padding strip took (ret 4 is
c2 04 00): as few stripped bytes as complete it are put back.
`8D 64 24 00` joins the alignment fillers. Seeds need no caller. A gap
with no static caller still gets one, and its note says a table may
reach it.

## D2: typed data

A gap that is not code is split into runs. At each position the longest
run any detector takes wins:

- fill: 00, CC, 90 or FF repeated;
- string: zero-terminated ASCII or UTF-16LE;
- pointer, code-pointer and function-pointer tables;
- float tables, at least 3 finite values with magnitude between 1e-12
  and 1e12;
- integer tables, at least 3 values under 0x10000 or small negative;
- CRC-32 tables;
- 16-bit tables;
- byte tables;
- the switch index table after a pointer table: bytes below its entry
  count.

Dword detectors only start 4-aligned. Read off alignment, a pointer
table's bytes pass for floats, and MSVC aligns its tables.

What no detector takes:

- 7 bytes or less between typed runs, in a gap that is at least 75%
  typed, is "short fields", data;
- a run Ghidra labelled only as data (`DAT_`, `PTR_`, `s_`, `u_`,
  `switchdataD_`) is data;
- anything else is residue, with a reason and the places a dword points
  into it.

## D3: references

The XBE has no relocations, so references come from a scan of every
dword at any alignment in the image's code and data sections. Game asset
sections (models, maps; executable-flagged, no functions) are left out:
they hold any value by chance.

## D4: spans at not_function starts

The analysis grew sub_0033006F's tail-jump alias span over the bytes of
the dropped sub_00330162 (naming-push D6). Coverage caps a function's
span at the first `not_function` start inside it, so those bytes are
classified like any gap. The analysis itself is untouched, so gen does
not move.

## D5: what is left out

- No runtime trace: the dispatch-miss log (`[ICALL] Failed to resolve`)
  is read from the golden runs' logs, and the goldens log no misses.
- Ghidra is consulted, not run: its exported labels from the naming
  projects (`runs/ITEM-ghidra/`) are the second opinion.

## D6: seeds that would change an existing body stay out

A seed must only add functions. Two candidates would split an existing
function, because the analysis takes their jump target as a new function
start and the body around it changes (gen_diff --functions shows it).
They stay "code, not seeded" and are listed in the residue files:

| game | VA | code | what it would split |
|---|---|---|---|
| BLiNX 2 | 0x002DA61D | call; jmp back into the function before | sub_002DA618 |
| BLiNX 1 | 0x0012B9B5 | call; jmp back into the function before | sub_0012B9B0 |

Both are C runtime x87 shared tails. Seeding them is a follow-up, and it
needs the analysis to take a jump into a body as a label, not a new
function.

The table had two more rows, and they were retried after the final gen
(review, 2026-12-24): BLiNX 2 0x002DAA29 and BLiNX 1 0x0012BD5D, each an
fstp st(0) that runs into a jmp to 0x002DA6C8 or 0x0012BA60. Those
targets sit two bytes into sub_002DA6C6 and sub_0012BA5E (after their
own fstp st(0)). Seeding still splits those bodies: gen_diff shows
sub_002DA6C6 and sub_0012BA5E changed (the fstp and the code after it
move to a new function, and the body falls through to it). So they stay
out too, under the same follow-up:

| game | VA | code | what it would split |
|---|---|---|---|
| BLiNX 2 | 0x002DAA29 | fstp st(0); jmp 0x002DA6C8 | sub_002DA6C6 |
| BLiNX 1 | 0x0012BD5D | fstp st(0); jmp 0x0012BA60 | sub_0012BA5E |

## D7: entries one after another

The C runtime's x87 math area is a run of small entries, each ending in
ret or jmp. A seed's body stops at its first terminator, so each
following entry is seeded on its own: one seed per boundary after a ret
or jmp in a code gap (`entry_boundaries`, in the seeds-out rows).

A boundary that an earlier branch in the same gap targets is a label of
the entry before it, not an entry, and the rule now skips it. Two seeds
from before that rule are such labels: BLiNX 2 0x002DAA08 (the jne at
0x002DA9F8) and BLiNX 1 0x0012BA54 (the je at 0x0012BA32 and
0x0012BA49). Their notes say so. They stay seeded: gen already emits a
tail call to each, and dropping them would change the bodies that hold
those branches.

## D8: code is not data

x87 code uses few byte values (dd d8 dd d8 d9 ee c3), so it would pass
for a byte or 16-bit table. A run those detectors take is checked: if it
decodes through to a closing ret or jmp with no data opcodes, it is not
data. Where code starts in an unexplained run, segment() steps a whole
instruction at a time, never one byte, so it stays on the instruction
stream. An alignment filler mid-gap, right before a table, is fill.
