# GLES on the phone: the occlusion close, per-draw cost, zero-copy present

## Why

BLiNX 1 on the Android phone (Moto Edge 20 Lite, Mali-G57, GLES backend)
is walker-bound in rd12's opening view (runs/profile-entry, 2026-12-04):
34.5 ms a flip at 1x, the walker busy 33 to 39 ms. Three costs remain that
the gles-backend P4 rounds did not take:

- **The visibility tests' close** costs 5.8 ms of walker time a flip at 1x
  and 9.8 ms at the user's settings (2x), for 42 tests a flip. It grows
  with the render size, so it is not the calls' own CPU cost: each test's
  end puts down a client-mapped barrier and a fence, and on a tiler that
  cuts the render pass at every report.
- **Issuing the draws** is 19 ms a flip: 1398 draws, 8.9k GL calls, of
  them 1724 query calls (polls of the 42 tests) and 7.0 ms in the draw
  calls themselves.
- **The window's frame** is blitted into an `AHardwareBuffer`, locked a
  flip later, copied to the SDL presenter's slot (0.37 ms at 1x, 1.27 ms
  at 2x on the walker) and uploaded again on the main thread
  (gles-backend task 6.1, done by the user's 2026-12-03 decision).

## What changes

Toolkit only (`src/d3d/nv2a_pb_gles.c`, `src/d3d/gles_host.c`,
`src/video/fb_present_sdl.c`); no walker or shared-layer change, so
Metal, D3D11 and the CPU rasteriser build and run the same code.

1. **Shared, deferred fences for visibility tests**. A test's
   end only ends its GL query. One barrier and one fence then cover every
   test ended since the last, put down at the next draw-framebuffer change,
   the flip, or a settle wait. The default when the occlusion settle has
   no budget (`occ_settle_us` 0, Android's default); with a budget
   (desktop, deterministic and golden runs) the fence stays at each test's
   end, as before. `RECOMP_DEBUG=gles_occ_fence=test|pass|flip` for A/B.
   A result is read once its fence has signalled, without polling the GL
   query; the query's own result is read only where the count needs it.
2. **Draw calls with their index range**:
   `glDrawRangeElements` with the range the ring holds, so the driver does
   not read the indices to find it. `RECOMP_DEBUG=gles_draw=elements`
   for A/B. Further per-draw trims as measured (design).
3. **Zero-copy present on Android** (gles-backend 6.1): the
   presenter imports the backend's window images (`AHardwareBuffer`) into
   the SDL renderer's GLES context and draws them as SDL textures, so the
   overlay, filters, shots and letterbox are unchanged; the lock, copy and
   upload go. The CPU readback stays the fallback.

## Impact

- Counts are unchanged in every mode (same slot value after the same
  barrier). With no settle budget, how soon a result lands moves, as the
  user accepted for the Android settle default (2026-12-04): a report is
  already answered from its address's last count at the walk end.
- Opt-out keys are debug-tier A/B knobs, with `docs/env.md` rows.
- Gates: Mac build (GLES on), POSIX ctests, Deck GLES on Mesa vs Metal,
  the phone (flips/s, walker, close and readback ms before and after).
  No walker change, so the Metal and D3D11 goldens are not affected; the
  BLiNX 1 Metal @attract byte-identity is still checked.
