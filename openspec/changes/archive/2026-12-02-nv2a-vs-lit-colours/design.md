# Design

## Why a tail, not shader code

The toolkit already draws fixed-function batches through synthesised
microcode (`nv2a_vsh_ff.c`). So every consumer of a vertex program (the
CPU interpreter, the HLSL and MSL translators) runs fixed-function work
through one path. The lit colours reuse that path:

- The title's program runs from its start slot to its FINAL.
- That slot loses its FINAL flag.
- The fixed-function eye-space position and normal code follows, then the
  lighting code (the same emitters as `nv2a_ff_build`: `eye_normal` and
  `lit_colours`). It writes oD0, and oD1 with specular on.
- The last tail slot is FINAL.

The tail reads the vertex inputs: v0 position, v1 weights, v2 normal, and
v3/v4 when colour material picks them. It never reads the program's
outputs. On hardware the lit colours come from the fixed-function
pipeline, which takes the vertex attributes, not the program's oD0/oD1.

## Constants

The light constants (k, scene ambient, emission, specular curve, then nine
rows per light) do not live in the transform context. The fixed-function
path places them in the top 79 rows for the draw. Over a program those rows
can hold the title's constants, so the tail gets a window instead:

- `nv2a_ff_lit_rows(r)` rows: the fixed seven, then the lights up to the
  last enabled one.
- The window is the highest run of rows that the program never reads,
  searched downwards from the top.
- It never starts below 0x40 (XF_TG0MAT). The rows below hold the
  model-view, inverse model-view and skinning matrices and the eye
  position. The tail reads those in place, as hardware shares that memory
  with the program constants.

The executor saves the window's rows and the displaced slots. It writes
the tail's program and constants for the draw, then restores both. The
synthetic `prog_dwords` (`0xC0000000 | serial`) keeps the backends' program
memo from reusing the title's shader.

## Refusals

When the tail cannot join a program, the program keeps its own colours,
the batch is counted, and the first programs print why:

- a constant read through a0: it can read any row;
- constant writes on (CXT_WRITE): the program could write into the window;
- no free window;
- title and tail together longer than the 136 slots.

## Tests

`tests/nv2a_vsh/nv2a_vsh_ff_test.c`:

- The decision table.
- A pass-through title (the unlit fixed-function program) joined with the
  tail. It must give test_infinite's hand-worked lit colours and keep the
  title's other outputs bit for bit, including its point size, which reads
  a top row the window must avoid.
- The specular alpha rule.
- A title at slot 40.
- The parser reading the joined program, with one FINAL.
- Each refusal.

The `nv2a_ff_build` refactor emits the same microcode as before. This was
checked over 200k random register states against the old builder.
