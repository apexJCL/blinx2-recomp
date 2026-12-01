# Tasks: walker-merge-ff-aspect

Toolkit branch `feat/ITEM-merge-aspect` (off `posix-host/portability`
13c00d1d): a332eedf.

## 1. Walker

- [x] 1.1 `ff_begin(probe)`: a probe returns -1 for a program that does not
      fit and counts nothing; the draw calls `ff_begin(0)`.
- [x] 1.2 `merge_on`: a fixed-function batch that `ff_begin` takes is asked
      `merge_placed(1)` with its synthesised program in place, then
      `ff_end()`; a batch that does not fit is not held; others are asked
      with 0 as before.
- [x] 1.4 `merge_on`: a fixed-function batch with depth off is refused
      before the probe, since both gates refuse depth off first (review).
- [x] 1.3 `nv2a_pb_state.h`: the `merge_placed` comment says what
      `program` means for fixed-function batches.

## 2. Backends

- [x] 2.1 Metal and D3D11: no change. Both gates read the walker's current
      vertex-program state. Checked in `metal_merge_placed` and
      `d3d11_merge_placed` (`WORK_INT`, synchronous).
- [x] 2.2 CPU backend: no hook, keeps building.

## 3. Tests

- [x] 3.1 ctest `pb_draw_merge`: fixed-function batches under Hor+ are held,
      asked with 1 and their program in place; the stream's `prog_dwords`
      and `batches_ff` are back after the question; they merge on a yes
      and draw alone on a no.
- [x] 3.2 `tests/posix_ctest.sh build/posix-ctest`: 0 FAIL.
- [x] 3.3 ctest: the probe puts back the program slots and light rows; a
      depth-off FF batch is not asked; a program too long is neither held
      nor asked and `ff_too_long` counts the draws only; the composite flag
      is cleared after the block so the snap cases are pass-through again.

## 4. Gates

- [x] 4.1 Mac build of BLiNX 1 and BLiNX 2 on the branch.
- [x] 4.2 `notes/build-all.sh` with `TOOLKIT=` the branch.
- [x] 4.3 BLiNX 2 goldens: Metal (Mac) and D3D11 (PC, native Windows).
      BLiNX 1 has no golden.json; the rd12 frame match below stands in.
- [x] 4.4 BLiNX 1 rd12 at 16:10 and 4:3, 2x: walk and draw ms, batches per
      draw, before and after, merge on and off, on Metal and PC D3D11.
- [x] 4.5 Hor+ frame match: 16:10 with merging against `pb_merge=0`
      (deterministic dumps, Metal and D3D11); 4:3 before against after.
- [ ] 4.6 Deck (Proton) run of rd12: at the next free Deck slot.
- [x] 4.7 JSRF coverage: the city and title scene draw through fixed
      function. 16:9 Hor+ at 2x, merging against `pb_merge=0`, on Metal and
      PC D3D11; batches per draw against 13c00d1d. The probe is asked and
      says yes, but JSRF's stream ends every chain at a state method, so
      batches per draw stays 1.00 at any aspect. Probe cost under 1%;
      frames match (design.md, JSRF).

## 5. Follow-ups

- [ ] 5.1 The FF key leaves out the composite matrix, so an orthographic FF
      pass with depth on shares the 3D gate's answer. `merge_on` could
      refuse FF batches whose composite fourth column is (0,0,0,1). Not
      fixed here.
