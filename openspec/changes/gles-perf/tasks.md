# Tasks

Toolkit branch `gles/perf` in `wt/gles-perf/xboxrecomp` off
`posix-host/portability`; cat branch `gles-perf` (this spec, `docs/env.md`).
Measurements with runs/profile-entry's scripts (r3: moving at 1x; r5:
traced at the user's settings); runs in `D:\bench\archive\gles-perf/`.

## 1. Occlusion close

- [x] 1.1 Shared counted fences (`OccFence`), `s_unfenced`, `occ_fence_now`;
  a test's end ends its query only; fence at the pass end, flip, settle
  wait; results read once the fence signals.
- [x] 1.2 `gles_occ_fence=test|pass|flip`, default by settle budget;
  `recomp_env` and `docs/env.md` rows; the trace's `fence` field.
- [x] 1.3 Deck GLES on Mesa: smoke (exact counts) and deterministic
  @attract census equal to `gles_occ_fence=test`.
- [x] 1.4 Phone: walker close + fence ms, flips/s, GL query calls, settled
  stale/amended, before and after; deterministic @attract census equal.

## 2. Per-draw GL cost

- [x] 2.1 `glDrawRangeElements` with the ring's range; `gles_draw=elements`.
- [x] 2.2 Phone: GL draw ms and flips/s, A/B.
- [ ] 2.3 Further trims from the phone's GL-call breakdown (design): not
  taken here; after 1.1 the queries are gone from the top kinds and vao
  (about 1.7 calls a draw) leads. Left for a follow-up.

## 3. Zero-copy present (gles-backend 6.1)

- [x] 3.1 Presenter: an Android GL image slot path in `fb_present_sdl.c`
  (import, SDL texture wrap, release fence), readback as fallback.
- [x] 3.2 Backend: blit into the presenter's image, publish with a fence.
- [x] 3.3 Phone: walker readback ms, main-thread upload gone, lifecycle
  (HOME/back; rotation skipped: it would need a system setting), window
  shot, overlay.

## 4. Gates and merge

- [ ] 4.1 Mac build (GLES on), POSIX ctests 0 FAIL.
- [x] 4.2 BLiNX 1 Metal @attract byte-identical against main.
- [x] 4.3 `notes/gles-perf/merge-note.md`.
