# Tasks: ao-shape-window

Toolkit branch `diag/ao-flicker5` (off `posix-host/portability` at
3afdaf07).

## 1. Trigger

- [x] 1.1 Keep the newest frame of each event count over 256 frames with
      events (`struct nv2a_ao_shape`, `NV2A_AO_SHAPE_WIN`); clear them at
      a loading screen; recompute `floor` at each `frame_end` (da3db4a0).
- [x] 1.2 Below the memo, from the second event, fire the first pass when
      the frame matches a remembered shape and no longer shape matches
      the same prefix (`ends_like_shape`) (da3db4a0).
- [x] 1.3 Ask for the colour copy at one under the floor and at each
      seen count from the floor up, as well as one short of the memo
      (`copy_here`); count the copies asked for in the `ao` summary,
      D3D11 and Metal (da3db4a0, c2c41bb1).

## 2. Tools

- [x] 2.1 `tools/ao_check`: steady frames with no pass, no early fire and
      no fallback; exit 1 on any (1d77ad9e).
- [x] 2.2 Skip frames with no usable fit (`ok=0`), with a pytest case
      (review, c2c41bb1).

## 3. Tests

- [x] 3.1 `test_deck_stage1_cycle`: the Deck trace's intro, cave and
      long9 replayed event for event, 0 missed. It fails on 11aa7978.
- [x] 3.2 Upper bounds per replay (review, c2c41bb1): passes at most the
      pre-fix count plus 5% (702, 278, 167), at most 2.5 colour copies a
      frame, fallbacks at most 2, 1, 2.
- [x] 3.3 `test_shape_expires` (a shape is forgotten after
      `NV2A_AO_SHAPE_WIN` frames) and `test_loading_clears_shapes`
      (review, c2c41bb1).

## 4. Evidence

- [x] 4.1 PC D3D11 AO-on intro, the Deck's config: 2 missed of 5,606
      (`bench-logs/20261108-123036`) → 0 of 5,584
      (`bench-logs/20261108-204309`).
- [x] 4.2 The user's Deck session, build 0441-c97815cf: 5,200 steady
      frames, 0 missed (`runs/ao-flicker5/deck-fixcheck-20261108-2117`).
- [x] 4.3 Copy cost, AO on, base 3afdaf07 against 1d77ad9e (design.md,
      Cost): no rise in frame ms on the Deck or on Metal at 2x, so the
      copies are not capped.
- [x] 4.4 Review fixes: stale comments, the comment on
      `ends_like_shape`, `struct nv2a_ao_shape` out of `nv2a_ao_trig`,
      the summary's `colour copies asked` (c2c41bb1).
- [x] 4.5 Gates at c2c41bb1: Mac build, posix ctests (164 pass, 0
      FAIL), ao_check pytest (5) and ruff, BLiNX 2 goldens on PC D3D11
      (stock, AO off): attract, stage1 and story pass
      (`bench-logs/20261108-214617`, `-214747`, `-214949`).
