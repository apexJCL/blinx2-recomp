# Merge across face changes and redundant writes

## Why

On the Deck at render scale 2 the walker is the frame,
and under DXVK most of its cost is paid per backend draw. Draw merging
 joins back-to-back triangle batches only when nothing but BEGIN,
the indices and END sits between them. BLiNX 2 @stage1 makes about 4.8k
batches and 2.2k draws a flip: 2.2 batches a draw.

The method log of one stage1 flip (flip 2100) shows what ends a chain.
Of 4,798 pairs of joinable batches, 2,598 already merge, 71 have only
writes of the value already set between them, and 2,129 change some state.
In 1,314 of those 2,129 the only change is `SET_CULL_FACE`: the game draws
its strips with the cull face flipped between FRONT and BACK, batch by
batch, to suit each strip's winding, and re-sends `SET_CULL_FACE_ENABLE 1`
with it. The next breakers are texture offsets, alpha test and reference,
and transform constants: real state, which one draw cannot carry.

## What changes

- **Toolkit (`nv2a_pb_exec.c`, `nv2a_backend_common.c`):** a held chain
  stays open across
  - a `SET_CULL_FACE` that sets FRONT or BACK, and a `SET_FRONT_FACE` that
    sets CW or CCW, while the face it replaces was one of those too. A
    batch whose cull parity (which winding gets culled) differs from the
    chain's first batch joins with each triangle's first two indices
    swapped, which culls the same triangles under the chain's faces and
    keeps each triangle's last vertex. The chain draws with its first
    batch's faces, and the faces the stream set are restored after;
  - a write of the value already set to `SET_CULL_FACE_ENABLE` or to a
    `SET_VERTEX_DATA_ARRAY_OFFSET` / `_FORMAT` register.
  Only between batches: inside a batch any method still ends the chain.
- The rule lives in the executor, so Metal and D3D11 get the same draws.
  Neither backend uses the faces for anything but the cull state (no
  front-facing input to a shader, no two-sided lighting, no per-face
  polygon mode), so the frames do not change.
- `pb_merge` gains `=narrow`: the stock rule only, for A/B. `=0` stays off.
- `RECOMP_DEBUG=pb_merge_why`: per flip, in the `[PB-PERF]` cadence, the
  count of chains ended by each method, to see what breaks merges in
  other titles without a method log.

Behaviour: the same triangles in the same order with the same culling, so
goldens stay as they are. Counters and golden anchors stay per guest batch.

## Not in scope

Merging across texture, alpha or transform-constant changes (atlases,
per-vertex state, a CPU transform): each is real state, out of reach of a
list draw. BLiNX 1 1-3 numbers wait for the Deck or a Mac replay.
