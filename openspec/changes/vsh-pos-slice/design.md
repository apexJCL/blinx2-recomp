# Design

## D1. The slice is exact for oPos

`nv2a_vsh_run` is deterministic: temps start at zero, the outputs at
(0, 0, 0, 1), and the callers pass `const_write` 0, so a run's oPos depends
only on the instructions whose writes reach it. The slicer walks backward
from the first FINAL with a liveness set per component: bit `4r + c` for
R0..R12 (R12 is oPos), bit 52 for a0.

- An instruction is kept when it writes a live component. Its definite
  writes then kill what they cover: MAC MOV..SGE under the MAC mask, ARL
  to a0, every ILU op under the ILU mask (to R1 when the MAC unit also
  acts), and the output write when it targets oPos.
- A kept instruction makes its sources' swizzled components live, and a0
  when it reads a constant through A0X. Every unit of a kept instruction
  runs as before, so a component it also writes that nothing needs is
  harmless.
- The FINAL instruction is always copied, so the slice stops where the
  program does, but it adds its reads only when it is needed itself.
- Registers past R12 are not tracked: the run treats them as the program
  does, and the fuzz covers random register fields.

ok is the same, since both runs reach FINAL. A program with no FINAL from
start yields no slice; the caller runs it whole.

## D2. The cache key is the program words

The slice holds no result, so constants and inputs are not in the key;
new constants reach oPos at once. The key is the words from start to
FINAL, compared whole with `memcmp`, since the backends' 32-bit program
hash is no identity, and a program rewritten in place must miss. The set
index hashes only the length and the first, second and last slots:
hashing every word cost about what the slice saves.

32 sets of 4 ways, round-robin within a set: BLiNX 1 alternates two
large programs that a direct-mapped table of 64 kept evicting (about
800 misses a flip). It is walker-thread state, like the interpreter's
counters: every caller runs in the backends' `on_draw`.

## D3. Measured

BLiNX 1 1-3, enhanced, Mac Metal, flips 1666-1891: `ao` 0.484 to 0.198 ms,
`aspect` 0.077 to 0.065 ms, interpreter steps 69k to 18k a flip,
about 1380 slice hits and no misses a flip.

On the Deck (D3D11 under Proton, Mac-built exes, enhanced config with
AO, snap_2d, 16:10 and draw_distance 1.5), heavy window, mean of 2 runs
an arm: walk 32.97 to 31.59 ms a flip, draw 14.63 to 13.38 ms; fast
window walk 29.47 to 28.40 ms. The frame stays at the 30 fps vsync.
