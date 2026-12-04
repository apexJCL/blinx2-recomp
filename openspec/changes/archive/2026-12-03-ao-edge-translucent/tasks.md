# Tasks: ao-edge-translucent

Toolkit branch `fix/ao-edge-1056` (off `posix-host/portability`):
9276544e (the colour mask), d547dcbe (the flat gate and review fixes),
c174222e (the trace mark).

## 1. Top-up rule

- [x] 1.1 Copy the colour each non-fallback, non-view pass leaves; before a
      top-up, copy the colour now; bind both (slots 3 and 4), D3D11 and
      Metal.
- [x] 1.2 Shader: where depth is unchanged and the colour moved past
      `NV2A_AO_TOP_LO`/`HI`, take the full map instead of the ratio; the
      CPU model (`nv2a_ao_comp_px`) follows it.
- [x] 1.3 Skip a top-up whose `left` copy is missing or the wrong size, and
      count it.

## 2. Flat gate (review H1, M3)

- [x] 2.1 `nv2a_ao_flat_draw`: no depth test, ALWAYS, or a modulating
      blend. `nv2a_ao_drew` records it for the occluded target; the top-up
      latches it (`top_flat`), a dropped top-up hands it on, the frame end
      clears it.
- [x] 2.2 Mode 3 (`p3.w`): a flat top-up keeps the ratio and binds no
      colour copy (no now copy), both backends.
- [x] 2.3 The `ao` trace counts flat top-ups; `ao_frames` marks them `+`.

## 3. Review fixes

- [x] 3.1 L1: `test_comp_translucent` uses the record `t` and checks the
      double darkening `(1-a)·F·occ·(1-occ)` exactly.
- [x] 3.2 L2, L3: the shader doc names the C macros and the 16-bit step.
- [x] 3.3 L4: a view pass drops the `left` copy, both backends.
- [x] 3.4 L5: this change.

## 4. Tests and evidence

- [x] 4.1 ctests: `test_comp_hud_in_topup` (a HUD-like pixel in a top-up:
      occluded without the gate, untouched with it), `test_flat_draw`,
      `test_flat_window` (the HUD-then-3D shape: flat top-ups on HUD
      frames, not on depth-tested translucent ones; a dropped top-up; other
      targets; the trace mark).
- [x] 4.2 M2, the acceptance row (`runs/ao-edge/edge-measure.txt`): PC
      D3D11, `pool-hold.txt`, camera still. One-pass against multi-pass
      flips: +4.0 before, -1.4 after.
- [x] 4.3 H1: `@story-hub` with AO on, Deck settings.
      - PC D3D11, exe f1ff5aacaf14 (toolkit c174222e;
        `bench-logs/20261108-233503` and `-233900`): 5,883 passes, 8
        top-ups, all 8 flat (`ev=z462*,z817+`, flips 3967-3974). Dumped
        (`dump-hub2`, `topup.py`): each flat top-up left every pixel it
        did not newly draw with depth unchanged (mean 0.00-0.01 grey over
        the frame). What it darkened (up to 12.7 mean over ~1,000 pixels)
        is Blinx walking in at the bottom right: new depth, occluded as
        before the change.
      - Mac Metal (2x, quiet, toolkit c174222e,
        `runs/ao-edge/mac/run-hub1.log`, `run-hub2.log`): 5,938 passes, 56
        top-ups, 0 flat, in 16 frames (2005-2012, 2121-2128 in hub2) whose
        every event is a 3D chunk (`z544*,z670*,...,z1333*`). No draw without
        a depth test fell in those windows, so no HUD pixel was in one.
- [x] 4.4 M1, creases under a glow across pass-count changes:
      - PC hub: no non-flat top-up ran, and the flat ones changed nothing
        outside new depth (4.3), so no crease changes with the pass count.
      - Metal hub (`mac/dump-hub2`, `topup.py`): the 16 six-pass frames are
        a fade-in. Each top-up darkened the pixels drawn in its window by
        0.00-0.71 grey mean (at most 7) and the rest by 0.00: no double
        darkening.
      - The pool pan's non-flat windows are the water's (M2, 4.2).
      No depth-tested additive draw was seen in a non-flat window; that
      case stays in the design's cost list.
- [x] 4.5 M4, PC D3D11, pool pan, render scale 3 (2304x1440, 13.3 MB a
      copy), exe f1ff5aacaf14:
      - AO on (`bench-logs/20261108-234650`): 2,113 passes, 547 top-ups (2
        flat), 2 fallbacks, AO GPU 3.23 ms a pass. Copies: 2,111 post +
        545 now + 2 fallback = 2,658 over 1,566 occluded frames, 1.7 per
        occluded frame (about 1.35 GB/s of copy traffic at 30 fps).
      - Frame: wall 29.98 ms (AO on) vs 30.03 ms (AO off,
        `-234854`), walk 8.33 vs 7.82 ms; both hold lock30.
      - The post-pass copy is kept (design, "Copies").
- [x] 4.6 Gates at c174222e: posix ctests (0 FAIL), Mac build, BLiNX 2
      goldens on PC D3D11 on exe f1ff5aacaf14 (`runs/f1ff5aacaf14`):
      attract, stage1, story pass (`runs/ao-edge/pc/golden-gate2.log`).
- [ ] 4.7 Follow-up: an AO-on Deck (Proton) measurement of the copies'
      cost, once the Deck is back in use.
