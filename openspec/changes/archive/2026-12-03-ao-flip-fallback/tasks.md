# Tasks: ao-flip-fallback

Toolkit branch `fix/ao-flicker-3` (off `posix-host/portability` 856c3eac).

## 1. Trace and trigger

- [x] 1.1 Count late draws and skipped top-ups in the `ao` trace (8bcaa6a8).
- [x] 1.2 Report declined passes to the trigger; one draw stream for both
      backends (fbfc2b30).
- [x] 1.3 At most one retry a frame after a dropped first pass (498d482a).

## 2. Fallback

- [x] 2.1 Copy of the 3D target at the event one short of the memo, and a
      fallback pass at the flip for a frame that ends one short; the tail
      rule is gone (98984cfb).
- [x] 2.2 Mask by how far a pixel's colour moved since the copy, a ramp
      from 0.06 to 0.20 (7ce3858b).
- [x] 2.3 Fallback only on the target the flip shows (498d482a).
- [x] 2.4 D3D11 and Metal mirror each other: copy, bindings, `p3.w = 2`,
      blend, dump tags.

## 3. Tests

- [x] 3.1 `tests/nv2a_scene_ao`: the Mac hub's 4/3 streaks, a lost chunk,
      the fallback's edges (declined, freed target, after a pass, another
      target shown, nothing shown), a persistent decline, and the mask in
      C and as the whole shader line in MSL and HLSL.

## 4. Evidence

- [x] 4.1 D3D11 (native Windows) on the hub's 4/3 variant: fallbacks run,
      no frame left without AO (bench-logs 20261108-001645, -002858,
      -004900).
- [x] 4.2 Metal (Mac, scale 3, 16:9) on the same 4/3 variant (the CHALLENGE
      drill dialog). Real time from an empty save: 9 fallbacks, no frame
      left without AO once in the hub. Deterministic and reproducible:
      `runs/ao-flicker3/mac-load43.sh` (@story-load from the team-A save
      `save-team-a`, menu wait 4.5 s, `RECOMP_DEBUG=deterministic`).
      Fallbacks then land on flips 1001, 1089, 1150, 1212, 1286, and so on.
      In 12000 flips: 122 fallbacks, 0 missed (the pre-fallback build
      fbfc2b30 misses 122 in the same run).
- [x] 4.3 An `ao_dump` pair, Metal fallback frame 1089 vs D3D11 fallback
      frame 4130: 20.4% vs 20.5% of lit pixels darkened, mean ratio 0.865
      on both, p5 0.623 on both. The neighbouring full passes match too
      (23.0% vs 23.2%, 0.867). The images match by eye.

## 5. Cost

AO on, mean per flip, the fallback build against the one before it.

| Host | State | Before | After |
|---|---|---|---|
| Mac Metal (scale 3), flips 1500-11500 | 4/3, deterministic | wall 25.73 ms, GPU 25.14 ms | wall 25.82 ms, GPU 25.35 ms |
| PC D3D11 (scale 3), flips 4500-16000 | 2 events, copy every frame | wall 19.15 ms, 59.2 flips/s | wall 19.32 ms, 58.8 flips/s |

The cost stays under 1%, so the copy needs no tighter gate. AO off does not
change.

## 6. Gates

At toolkit 498d482a (golden) and bd9f3ac6 (build and ctests; bd9f3ac6 only
rewraps a comment):

- [x] 6.1 Mac build (`blinx2 build macos`) at bd9f3ac6.
- [x] 6.2 POSIX ctests at bd9f3ac6: 164 pass, 0 FAIL, `nv2a_scene_ao`
      passes (`runs/ao-flicker3/mac-ctest3.log`).
- [x] 6.3 PC D3D11 golden (native Windows): attract pass-with-known, stage1
      pass, story pass-with-known (which now matches); bench-logs
      20261108-022601, -022930, -023408.

## 7. Follow-ups (TASKS.md)

- `has_depth` differs between the backends: D3D11 passes
  `rt->has_zeta || v->depth_enable`, Metal `rt->dt != NULL || use_z`
  (stencil-only on Z24S8 counts). Align it.
- The AO textures (`s_ao_tex`, `s_ao_rec`, the two `s_ao_snap`) stay
  allocated after AO is turned off from the menu. Free them on the on-to-off
  transition in `ao_flip`, on both backends.
