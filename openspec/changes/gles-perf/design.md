# Design: GLES phone costs (occlusion close, per-draw, zero-copy present)

## Context

Evidence: runs/profile-entry (2026-12-04, Moto Edge 20 Lite, Mali-G57
r32p1, BLiNX 1 rd12's opening view). At 1x a flip is 34.5 ms, walker busy
33 to 39 ms: issuing draws 19 ms (GL draw calls 7.0, vertex streams 4.5,
texture setup 1.4, pixel-shader setup 1.6), decoding 19 ms; 18.6k batches
merged into 1398 draws, 8.9k GL calls a flip. GL calls a flip by kind
(r2-warm): draw 1398, vao 2201, query 1724, tex 1089, smp 637, ubo 612,
raster 585, prog 432, blend 127.

The visibility tests' own GL time, a flip (traced):

| run | scale | GPU ms | begin | close | result | flush | readback (read, map, hand-off) |
|---|---|---|---|---|---|---|---|
| r2-warm | 1x | 25.5 | 0.19 | 5.98 | 0.04 | 0.02 | 0.17, 0.12, 0.37 |
| r5-user-cost | 2x | 45.1 | 0.21 | 9.80 | 0.05 | 0.02 | 0.18, 0.23, 1.28 |

The settle at `occ_settle_us` 0 (Android's default): of r2's 138170
reports, 110431 were settled from their address's last count (80%) and
6015 amended later; r5: 53051 of 62570 (85%).

## D1. Shared, deferred visibility fences

**Why the close costs what it does.** `occ_close` ran `glEndQuery`, a
`GL_CLIENT_MAPPED_BUFFER_BARRIER_BIT` barrier and `glFenceSync`; the report
then flushed. Its cost grows with the render size (5.98 ms at 1x, 9.80 at
2x, 42 tests a flip), which per-call CPU overhead would not do: on a tiler
the barrier and fence end the render pass, so each report is a submission
of the pass so far, and a tile store and reload on the GPU (r5's GPU time
45 ms at 2x is part of the same cost). The flush in `gles_on_report`
measured 0.02 ms only because the close had already submitted.

**What changes.** A test's end only ends its GL query and joins
`s_unfenced`. `occ_fence_now` puts down one barrier (counted mode) and one
fence for all of them, an `OccFence` they share and count. It runs:

- at a draw-framebuffer change (`st_draw_fbo`, `occ_pass_end`): the pass
  ends there anyway;
- at the flip, before its `glFlush`;
- in `occ_wait`, the settle's wait, for a test with no fence yet;
- in `occ_put`, for an ended test dropped before its fence (overflow, a
  scale change).

`occ_result` reads a test once its fence has signalled
(`glClientWaitSync`, timeout 0, the shared fence's state cached), and
reads the GL query's own result only where the count needs it (no
counters, or an inexact test). An unfenced test is pending, flush or not.

**Why counts cannot change.** A test's count is its slot's value after a
client-mapped barrier and a fence that follow all its draws, less its
base. The barrier and fence now follow more draws, never fewer; atomics
of later tests go to other slots. The Deck confirms it: deterministic
@attract with the full settle gives the same 29466 tests, 2550 visible,
every count exact, and byte-identical frames at flips 2300 and 2600 in
every mode.

**When results land.** With a settle budget (desktop 8 ms, deterministic
and golden runs) the settle's wait puts the fence down when it waits, so
counts are as before; still, the default there stays the old per-test
fence (`test`), so those runs keep their timing. With no budget
(Android) nothing waits: a report pending at a walk end is settled from
its address's last count (80 to 85% already, above) and amended when its
result lands. Deferring the fence moves more of the rest to that path; the
user accepted that trade for the Android settle default (2026-12-04: a
flare can react about a frame late). The phone run gives the new share.

**Rejected.** A fence per report without the flush (P4 measured one fence
and barrier per report instead of per test: no gain; the per-report fence
is the cost). Dropping the GL query when counting exactly (P4: no gain;
it is also the inexact fallback). Fencing at `on_report_pending` for the
checkpoint and semaphore defers: they would fence per report again, and
with no budget the walk end answers stale anyway.

`RECOMP_DEBUG=gles_occ_fence=test|pass|flip` picks the placement; the
trace's visibility line gains `fence` (barrier plus fence) beside `close`
(the query's end).

## D2. Per-draw GL cost

`glDrawElements` gives the driver no index range, so it reads the indices
to find the vertices to shade. Ours sit in the persistent, coherent ring
(P4 5.2), where a driver cannot keep a range per buffer, so every draw is
read from (likely uncached) memory. The ring already holds exactly
`base .. base + count - 1` (indices are relative to the batch's lowest,
then biased by the vertices' offset), so `glDrawRangeElements` passes
that range. Output unchanged (the Deck: byte-identical with
`gles_draw=elements`). Further trims are taken only as the phone's GL-call
breakdown shows them; P4 already measured and dropped a VAO cache, the ES
3.1 attribute format, a lazy GL query and skipping unused stages.

## D3. Zero-copy present on Android (gles-backend 6.1)

**Before.** At a flip the backend blits the frame into one of two
`AHardwareBuffer`-backed textures; a flip later it waits that blit's
fence, locks the buffer, and `xbox_FramebufferWindowPresentPixels` copies
it into the presenter's back slot (the hand-off, 0.37 ms at 1x, 1.28 at
2x); the main thread then uploads it with `SDL_UpdateTexture`.

**After.** The presenter's three slots may hold an image (`fb_slot.buf`,
a reference to the `AHardwareBuffer`). The backend keeps one GPU-only
image per slot (`gles_host_gpu_image_new`, no CPU usage bits). At a flip:

1. the image drawn at the last flip: its fence waited (normally passed),
   published into that slot (`xbox_FramebufferWindowImagePublish`), as the
   readback's frame-late hand-off;
2. `xbox_FramebufferWindowImageSlot` gives the new back slot once the
   main thread's last draw of it has finished (its release fence);
3. the frame is blitted into that slot's image and fenced.

The main thread imports a slot's buffer once into the SDL renderer's
GLES context (`fb_present_gles.c`: `eglGetNativeClientBufferANDROID`,
`eglCreateImageKHR`, `glEGLImageTargetTexture2DOES`) and wraps the texture
with `SDL_PROP_TEXTURE_CREATE_OPENGLES2_TEXTURE_NUMBER` as XRGB8888: the
buffer holds the same X8R8G8B8 bytes the readback handed over, which the
renderer read as XRGB8888 before, so colours are unchanged. SDL 3.4's
GLES2 renderer still calls `glTexImage2D` on a texture it is handed,
which gives it new storage and detaches the EGLImage (the first phone
build showed a black window under the overlay), so the image is attached
again after the wrap. Overlay,
filters, letterbox, integer placement and window shots go through SDL as
before. After a present that drew an image, an EGL fence on the
renderer's display is the slot's release fence.

**Why frame-late.** Publishing at the blit would need a cross-context
ready sync (an EGL fence from the backend's display waited by the
presenter's context). One flip late, the backend's own GL fence is enough
and latency is what the readback had.

**Lifetimes.** The slot holds a reference to its buffer, taken at publish
(ack thread); the import holds its own (main thread). A buffer the backend
frees (a resize, a context loss) lives on until both are dropped. A
renderer device reset drops the imports (their GL names went with the
context) and re-imports the shown frame.

**Fallback.** Any `RECOMP_DEBUG=gles_present` value (`sync`, `pbo`, the
new `readback`) keeps the readback; so does a presenter that takes no
images (not Android, a renderer other than `opengles2`, an entry point
missing: `[PRESENT] window images off: ...`), and a failed image
allocation (`[gles] window images off (...)`).
