# Design: merge across face changes and redundant writes

## D1. Cull parity

The executor and both GPU backends cull from `cull_face` (FRONT 0x404,
BACK 0x405, FRONT_AND_BACK 0x408) and `front_face` (CW 0x900, CCW 0x901).
A triangle is culled when its screen winding is the one these name:
`(cull_face == BACK) ^ (front_face == CW)` set means clockwise ones go.
Two batches with the same parity cull the same triangles whatever the
pair of values, and a batch whose parity differs from the chain's culls
the same triangles under the chain's faces once its winding is reversed.

So `nv2a_merge_add` takes a flip flag. With it, each triangle the batch
contributes is put as (v1, v0, v2) instead of (v0, v1, v2): the winding
reverses and the last vertex, the one flat shading and the triangle order
depend on, stays. The chain records the faces of its first batch; the
flush sets those in `s_vsh` for the draw (also the one-batch case, drawn
as it came) and puts the stream's values back after.

FRONT_AND_BACK, or any other value, ends the chain as before. Cull enable
is not part of the parity: an enable that changes ends the chain; one that
writes the value already set keeps it.

Why the faces matter for nothing else: the D3D11 backend builds its
rasteriser state from them (`rasterizer_state` in `nv2a_pb_d3d11.c`), Metal sets the cull mode and
winding on the encoder, the HLSL and MSL shaders read no front-facing
input, and neither backend does two-sided lighting or per-face polygon
modes. The CPU rasteriser does not merge.

## D2. Redundant writes

`SET_CULL_FACE_ENABLE`, `SET_VERTEX_DATA_ARRAY_OFFSET(i)` and
`SET_VERTEX_DATA_ARRAY_FORMAT(i)` are pure stores into executor state
(`s_vsh.cull_enable`, `s_gpu.attr[i]`). A write that leaves that state as
it is cannot change how the held batches draw, since the flush reads the
same state. The test compares with the state, not with the last value
written: the offset through `dma_resolve`, as its handler stores it.

Other methods stay chain-enders. A list of "pure" methods that grows by
need is safer than a general shadow-register test: several methods have
side effects with an equal value (constant and program loads advance a
pointer, the semaphore and notify methods signal, clears draw).

## D3. Where

`merge_continues` gains a default branch for these methods, taken only
when no batch is open (`!s_gpu.prim`). `merge_take` computes the batch's
parity against the chain's. `pb_merge=narrow` turns the branch off.

`merge_continues` also takes the subchannel now and ends the chain on any
method from a subchannel other than 0, in both modes. Before, it checked
only the method number, so a method from another subchannel that shares a
number with a 3D draw method could continue a chain. The narrow mode is
therefore not the old rule byte for byte; the difference shows only on
streams that interleave subchannels between batches.

## D4. Instrument

`pb_merge_why` counts, per method address, how many held chains it ended
(`merge_flush` from the method prologue), and prints the top five with
the `[PB-PERF]` line as `[PB-MERGE] flip N ends: 039C:812 1B00:300 ...`.
Debug tier, off by default, one array increment when on.

## Measurements

Mac Metal BLiNX 2 @stage1, flips 2000-2280, and the Linux/Proton host Proton D3D11:
draws per flip, batches per draw and walk ms, stock (`pb_merge=narrow`)
against wide, same exe. Stop rule: less than 20% fewer draws
on stage1, or any golden regression.

### Results (2026-11-12, exe of toolkit 02b000d9)

BLiNX 2 @stage1, flips 2000-2280, mean per flip, same exe, `pb_merge=narrow`
against the default (wide):

| Host | Arm | runs | draws | walk ms | draw ms | decode ms |
|---|---|---|---|---|---|---|
| Mac Metal | narrow | 2 | 2224 / 2229 | 8.81 / 8.69 | 3.94 / 3.92 | 4.23 / 4.12 |
| Mac Metal | wide | 2 | 927 / 936 | 6.70 / 6.54 | 2.33 / 2.43 | 3.52 / 3.39 |
| The Linux/Proton host Proton D3D11 | narrow | 4 | 2232 | 15.47 (13.88-16.10) | 6.43 | 8.40 |
| The Linux/Proton host Proton D3D11 | wide | 4 | 945 | 14.74 (14.15-15.32) | 4.30 | 9.78 |

(the Linux/Proton host: two `bench pacing` A/B rounds; the first round's wide arm also had
`pb_merge_why` on.)

Draws fall 57-58% on both backends. Metal's walk falls 24%. Under Proton the
backend draw time falls 33%, but the rest of the walk (`decode`: walk minus
draw minus present) rises by about 1.4 ms, so the walk falls only about 5%,
inside the run-to-run spread. The merged chains span exactly the vertices
their batches did (`notes/ITEM/span.py`: span/own 1.00), so the rise is
not extra vertex conversion; the Deck, the target, measures it next.
Goldens: D3D11 on the Linux/Proton host Proton and Metal on the Mac pass attract, stage1
and story.
