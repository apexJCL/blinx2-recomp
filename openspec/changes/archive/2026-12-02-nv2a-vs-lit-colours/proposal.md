# NV2A: lit colours replace a vertex program's oD0/oD1

## Why

Real hardware does this, and xemu and our backends do not. A vertex
program can run (SET_TRANSFORM_EXECUTION_MODE 2) while LIGHTING_ENABLE,
SPECULAR_ENABLE and LIGHT_CONTROL's SEPARATE_SPECULAR are all on. NV2A then
does not keep the program's oD0 and oD1: it writes the fixed-function lit
diffuse and specular there.

The evidence is the nxdk_pgraph_tests Specular goldens, captured on an Xbox:

- ControlFlags_VS: lighting on, one directional light, and a program that
  copies the vertex colours through. Its frame matches ControlFlags_FF.
- ControlFlagsLightDisable_VS: the same program with lighting off shows
  the vertex colours.

The tracker item found this. The floater it chased has lighting off, so this
change does not touch it.

## What changes

- Toolkit, `nv2a_vsh_ff`:
  - `nv2a_ff_lit_replaces` is the state decision.
  - `nv2a_ff_lit_over` appends a "lit tail" to the title's program. The
    tail is the fixed-function eye-space normal and lighting code, which
    rewrites oD0 and oD1.
  - The tail's light constants sit in a window of constant rows that the
    program never reads, at or above row 0x40.
- Toolkit, executor: `lit_begin` and `lit_end` wrap each draw, the way
  `ff_begin` does. They swap in the joined program and the window for the
  draw, then put the title's slots and rows back afterwards.
  - The CPU interpreter and the D3D11 and Metal translators all run the
    joined program as they run any program, so the backends cannot
    disagree.
  - `RECOMP_PB_FF=0` turns it off together with the rest of the
    fixed-function synthesis.
- A `[VSH]` report line counts program batches with lighting on, batches
  replaced and batches refused. The first programs to reach the state
  print a line in every run, so goldens and benches show which titles hit
  it.

## Scope

The exact condition only: a program running, with lighting, specular and
separate specular all on. The same goldens also show oD0 lit with lighting
on whatever the specular flags are (the diffuse rows of ControlFlags_VS and
ControlFlagsNoLight_VS). That wider rule is a follow-up, not part of this
change.
