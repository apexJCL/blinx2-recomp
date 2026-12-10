Conventions:
- **Branches and worktrees.** Toolkit branch `gles/backend` in
  `wt/gles/xboxrecomp`, off `android/groundwork` (30a518a7; toolkit base
  `posix-host/portability` 3565d5b7) until the groundwork merges, then
  rebased onto `posix-host/portability`. The CLI branch `gles/backend` goes
  off `main` in `wt/gles/xboxrecomp-cli`, and the blinx branch `gles/backend`
  off its `android/groundwork` branch in `wt/gles/blinx` (rebased onto `main` once that merges). The cat branch `gles-backend`
  holds this spec and the `docs/env.md` rows.
- **Builds** happen on the Mac (`export DEVELOPER_DIR=/Library/Developer/CommandLineTools`,
  under `lockf -t 3600 ~/.recomp-mac.lock`). Android builds follow blinx's
  `android-port` recipe. Linux binaries are Mac cross-builds, run on the Deck,
  or built on the Linux/Proton host's data drive when it is up on Linux. The Deck never
  builds.
- **Hosts.** No sound on the Mac (`SDL_AUDIODRIVER=dummy`). Run `df -h /`
  before anything that writes over 1 GB. Probe outputs go to
  `runs/android-probe/`, and runs and dumps to `runs/gles-backend/`.
- **Env keys.** New debug sub-keys go through `recomp_env` under `RECOMP_DEBUG`
  (`gles_caps`, `gles_present`, `gles_lose`), each with a row in
  `cat/docs/env.md`. No raw `getenv`.
- **Stock behaviour.** Enhancements stay opt-in and off. Goldens run at stock.
  References are never re-captured on gles.
- **Reviews.** Every merge gets a review. Its fixes go back to the
  branch's agent.
- **Tracker.** One item per phase under the tracker item, blocked by the tracker item's
  merge. They are filed by the orchestrator.

| Task | Mac build + ctest | Mesa smoke (Deck/the Linux/Proton host) | Phone (adb) | Metal golden | D3D11 golden | gles golden (Mesa) | CLI pytest/ruff |
|---|---|---|---|---|---|---|---|
| 1.x P0 probes | yes (probe builds) | no | yes | no | no | no | no |
| 2.1 key hoist | yes | no | no | **yes** | round sweep | no | no |
| 2.2-2.6 emitters, parity | yes | compile only | corpus compile | no | no | no | no |
| 3.x core backend | yes (GLES ON) | **yes** (both caps modes) | no | no unless shared code moves | no | **yes** (3.12 on) | 3.11 |
| 4.x phone bring-up | yes | yes | **yes** | no | no | yes | no |
| 5.x performance | yes | yes | **yes** (perf log) | if shared code moves | if shared code moves | yes | no |
| 6.x present | yes | yes | yes | no | no | yes | no |
| 7.x parity | yes | yes | yes | **yes** for D13 refactors | **yes** for D13 refactors | yes | no |

## 1. P0: facts (no toolkit merge; 1-2 d)

- [x] 1.1 `tests/gles_probe`: a standalone EGL probe through the vendored
  loader (3.2's loader can land here first, or the probe resolves its few
  calls itself). It prints:
  - `GL_VERSION`, `GL_RENDERER`, `GL_VENDOR` and `GL_SHADING_LANGUAGE_VERSION`;
  - the full extension list;
  - limits: `GL_MAX_TEXTURE_SIZE`, `MAX_VERTEX_ATTRIBS`,
    `UNIFORM_BUFFER_OFFSET_ALIGNMENT`, `MAX_FRAGMENT_SHADER_STORAGE_BLOCKS` and
    `NUM_PROGRAM_BINARY_FORMATS`;
  - whether a surfaceless context works, or only a pbuffer.

  Add it to `tests/android_device.sh`'s list, run it on the phone, and save
  the output as `runs/android-probe/gles-caps.txt`. Run it once on the Deck
  under Mesa as well.
- [x] 1.2 BLiNX 1 attract on the phone with `RECOMP_PB_BACKEND=null` and
  `RECOMP_TRACE=pb_cost`. Record flips/s and the walker, decode, rehash and
  vertex split. Repeat once with the CPU renderer as the baseline.
- [x] 1.3 The attract census on Mac Metal (BLiNX 1):
  - batches per frame and distinct VS and FS keys;
  - which combiner features are used (stage modes, signed, YUV, hex, W-depth,
    shadow compare);
  - render-to-texture, self-copy and window-copy use;
  - write-back triggers;
  - occlusion use, and whether a count changes a visible result;
  - decoded texture bytes per frame.

  The output is the P2 scope list.

  Done 2026-12-03 (design "P0 results"): toolkit 4f643304 (the probe, in
  `tests/android_device.sh`'s list; run on the phone and on the Deck's
  radeonsi and llvmpipe) and 3e907bb6 (`RECOMP_TRACE=pb_census`,
  `RECOMP_DEBUG=occ_bool`). The probe's phone run went through the Pi, not
  `android_device.sh` (no local adb). Attract uses the occlusion counts.
- [ ] 1.4 Record the results in TASKS and on the tracker item (the
  orchestrator; the spec side is in design "P0 results" and D2, D6, D8):
  - the `mali` caps preset (D2);
  - whether `EXT_clip_control` is present (D6);
  - whether the null run is under about 20 flips/s (Open question 7).

## 2. P1: key hoist and GLSL ES emitters (4-5 d)

- [x] 2.1 Move the 39-word combiner-key builder into `nv2a_backend_common` as
  `nv2a_ps_key_build()`. Metal and D3D11 call it.
  - Gate: HLSL, MSL and `basic_shaders` hashes byte-identical; Mac build and
    ctests; Windows cross-build.
  - Metal goldens (BLiNX 1 and BLiNX 2). D3D11 in the round sweep, or native
    Windows if the PC is up on Windows.
  - Done (toolkit c2bec2fc): the three hash tests unchanged, the key state
    byte-identical to the old inline code over 2M random keys, Mac BLiNX 1
    build and ctests pass; `nv2a_pb_d3d11.c` passes an llvm-mingw syntax
    check. Owed to the round sweep: the Metal goldens (BLiNX 1 and 2), the
    linked Windows build and D3D11. No before/after frame A/B: stock
    attract is not reproducible run to run.
- [x] 2.2 `src/d3d/d3d8_glsl.h` and `nv2a_basic_glsl.h`: the prologue
  (`#version 300 es`, highp for float, int and every sampler type), the
  `D3D8_GLSL_*` helper macros twinned with the MSL ones (SNAP_UV, SNAP_2D,
  WDEPTH, CLIP_KILLS, CSC), vs_pass, fs_basic, fs_basic_snap and the clears.
- [x] 2.3 `d3d8_vsh_glsl.c`, statement for statement `d3d8_vsh_msl.c`:
  - float4 attributes and the `c[192]` UBO;
  - clamped `a0` indices, `equal()`/`mix(bvec)` compares, `floatBitsToUint`
    NaN tests;
  - the epilogue with negated clip y and the `NV2A_GLSL_CLIP01` define (D6);
  - `gl_PointSize`.
- [x] 2.4 `d3d8_combiners_glsl.c`, statement for statement
  `d3d8_combiners_msl.c`:
  - `texture(s, uv, bias)`, `textureGrad` and `sampler2DShadow`;
  - `.bgra` output;
  - `discard` only when the key asks;
  - `gl_FragDepth` for W.
- [x] 2.5 `tests/d3d8_glsl_split`, hash-locked over the MSL test's programs.
  Plus a key-bit parity test over HLSL, MSL and GLSL: every key bit and VS flag
  changes each emitter's text. If glslang is approved (Open question 4), the
  test also runs `glslangValidator -S vert|frag` on the corpus and skips (77)
  when it is absent.
- [x] 2.6 Compile and link the corpus on the phone (a mode of `gles_probe` that
  reads the corpus files) and under Mesa on the Deck. Driver errors become
  emitter fixes or TASKS notes.
  - Done (toolkit 599210e8, 1a5cb4c9, 2ae9682c): 1735 texts (the split
    tests' programs and combiner sets, the basic texts, and BLiNX 1's
    attract census: 16 combiner keys, 40 vertex programs) and 895 links, no
    failure on glslang 16.7.0, Mesa 26.1.2 radeonsi and llvmpipe (Deck) or
    Mali-G57 r32p1 (phone). Mali compiles a text in 13.8 ms on average
    (82 ms at worst), about 30 ms a cold program: P4's program cache
    matters. Gaps until P6: tex_mag and textures.detile.

## 3. P2: core backend, offscreen (10-13 d)

- [x] 3.1 CMake option `XBOXRECOMP_PB_GLES` (default OFF): vendored glad (gles2
  3.0 plus the D2 extensions, and EGL) and the Khronos headers with licences
  under `third_party/`. Add `nv2a_pb_gles.c` and `gles_host.{h,c}`. EGL and
  GLES are `dlopen`ed, nothing links them, and the Mac build with ON passes.
- [x] 3.2 `gles_host`:
  - surfaceless EGL context (pbuffer fallback) with robustness where present,
    current on the ack thread;
  - `struct gles_caps` and the `RECOMP_DEBUG=gles_caps=mali|floor` masks;
  - the compiler id for `shader_cache`.
- [x] 3.3 Registration block in `nv2a_pb_exec.c` (`:7682-7693`) and the
  "ignored on gles" lines (`:7704-7738`, `enhance_menu.c:484` and `:3135`).
  `tests/pb_backend` asserts `pb_backend_built("gles")` under the define and
  `!` without it.
- [x] 3.4 Render targets and depth (D4, D5):
  - RGBA8 with the R/B swizzle, and `DEPTH32F_STENCIL8`;
  - `surface`, `rt_grow`, `rt_seed` and `zonly_surface` (twins of Metal's);
  - clears through scissored `glClearBuffer*` with invalidation on full clears.
- [x] 3.5 Rings with per-segment fences; the UBO ring (`c[192]` uploaded on
  `consts_gen` only); programs keyed VS × FS × clip define; the state shadow
  with its generation counter and per-flip call counts.
- [x] 3.6 `gles_on_draw` in `metal_on_draw`'s order:
  - float4 vertex expansion;
  - `nv2a_prim_to_list` with 32-bit indices;
  - dynamic blend, depth, stencil, cull and polygon offset;
  - samplers;
  - only the features 1.3 lists. The rest log "ignored on gles".
- [x] 3.7 The texture cache (a new texture name per change, the hint table,
  LRU, per-flip rehash, stale marks), the no-BC pack fallback, and a lower
  `RENV_TEX_CACHE` default on Android.
  *P2:* no pack on gles ("ignored on gles"); Android's default is 128.
- [ ] 3.8 Render to texture (`rt_texture`, self and window copies through
  `glCopyImageSubData` or `glBlitFramebuffer`), shadow-map depth sampling, and
  `blit_gpu` with `on_blit`.
  *P2 (toolkit gles/backend):* RTT, self and window copies, blits done;
  shadow-map depth sampling is not (unused in BLiNX 1's attract census): a
  shadow-compare batch is skipped with one "not on gles yet" line. Open.
  *P3:* not needed for the phone acceptance: no attract run on the Deck or
  the phone logs a "not on gles yet" or "ignored on gles" line. Open (P6,
  BLiNX 2).
- [x] 3.9 Lazy write-back and `sync_guest` (`rt_sync`, `write_back`,
  16-bit packing); boolean occlusion through `nv2a_occ_ops` (exact counts
  follow in 4.2a).
- [x] 3.10 Present (D9): the async double-PBO readback into
  `xbox_FramebufferWindowPresentPixels`, and `RECOMP_DEBUG=gles_present=sync`.
  Lifecycle (D10): the `host_lifecycle` hook, rebuild and reseed on loss, and
  `RECOMP_DEBUG=gles_lose=<flip>`. `cat/docs/env.md` rows for the three
  sub-keys.
- [x] 3.11 CLI: `golden_run.py` `BACKENDS` gains `gles`. Add a gles tolerance
  class in `golden.json` handling. Check, and extend where needed, the
  native-Linux golden recipe so `RECOMP_PB_BACKEND=gles` runs on the Deck or
  the Linux/Proton host. `uv run pytest tests` and ruff.
- [x] 3.12 `nv2a_backend_smoke`: a backend-probe vtable in place of the
  `#ifdef __APPLE__` Metal lookup, and the GLES exports of the same probes.
  Run `RECOMP_SMOKE_BACKEND=gles` on Mesa llvmpipe and radeonsi, each plain
  and with `gles_caps=mali`, including a `gles_lose` case.
- [ ] 3.13 The BLiNX 1 gles goldens on Mesa, at stock. Set the gles tolerance
  from these runs, no wider than needed. Record the verdicts and flips/s in
  TASKS.
  *P2:* BLiNX 1 has no golden.json (game.toml `[golden]` names none), so
  there is no `blinx1 golden` to run. In its place: deterministic attract
  runs on the Deck (radeonsi plain, `gles_caps=mali`, `gles_lose=7700`;
  llvmpipe plain and mali) against Metal references at the same flips,
  runs/gles-backend/p2-*. The demo renders correctly and holds the game's
  30 flips/s on radeonsi, but its frames are not flip-aligned between two
  runs even on Metal (stock vs `occ_bool`: bad 16-78%), so they set no
  tolerance. The CLI's provisional gles floor (pixel_tol 24, mae 3.0, bad
  3%) is set from the smoke (exact on every scene) and waits for a real
  BLiNX 1 golden set. Open.

## 4. P3: phone bring-up (3-5 d)

- [x] 4.1 blinx: the Android build with `-DXBOXRECOMP_PB_GLES=ON`. Smoke and the
  corpus compile pass over adb (`tests/android_device.sh`).
  *P3:* the option defaults ON on Android and the manifest asks for
  `glEsVersion 0x00030000` in a GLES build. `android_device.sh` gains
  `GAME_BUILD` (the smoke links the whole runtime, so it builds in the game's
  `build-android` by target), `DEVICE_ENV`, and exit 77 as a skip. On the
  phone (through the Pi): `gles_probe` and `nv2a_backend_smoke` pass (8
  scenes identical, occlusion 20000 and 15000 exact), `_noalias` and `_lose`
  pass, `_guard` skips (a Metal case).
- [x] 4.2 BLiNX 1 attract with `RECOMP_PB_BACKEND=gles`: `[GPU] gles` in the
  log; fb_dump frames pulled over adb to `runs/gles-backend/` match the Metal
  or CPU references within the gles tolerance.
  *P3:* `[GPU] RECOMP_PB_BACKEND=gles: executor draws through OpenGL ES` on
  Mali-G57 r32p1, 0 compile or link errors over the attract (40 vertex
  programs, 16 combiner texts, 76 programs). Frames are not flip-aligned
  between runs or hosts, so the check is scene-matched: a dump window around
  each Metal reference flip and the closest frame (design "P3 results").
- [x] 4.2a Exact occlusion counts (moved from P6, the user 2026-12-03): an
  SSBO `atomicAdd` with `layout(early_fragment_tests)` in ZPASS draws, keyed
  by an `occ_count` program-key bit, behind the caps check (ES 3.1 and
  fragment SSBOs; `gles_caps=floor` keeps the boolean fallback). Verify on
  Mesa first (smoke plus the BLiNX 1 gles goldens), then on the phone:
  BLiNX 1's attract lens flare and glare match the references in the demo
  frames (P0: boolean answers change 43 of 75). This is part of the P3
  acceptance.
  *P3:* a counting variant of each program (`#version 310 es`, the
  fragment main wrapped, `atomicAdd` after it) runs only inside a test; one
  counter slot per query in an SSBO, zeroed at its begin, read after a
  buffer-update barrier and the query's fence. A discarding program that
  writes depth or stencil, or a W-buffer one, keeps its own program and
  marks the test inexact (boolean answer; none in attract). The smoke gains a
  depth-tested case (15000 of 20000 pass; Metal agrees). Deck and phone
  census counts match Metal's (design "P3 results").
- [x] 4.3 Lifecycle on the phone: 10 home/back cycles, a rotation and a
  `gles_lose` forced loss, each recovering with a correct frame.
  *P3:* 10 HOME and relaunch cycles (10 suspend and resume pairs, frames
  continue), landscape to reverse landscape and back (the app is
  `sensorLandscape`; the phone's rotation settings restored), and
  `gles_lose=2100` mid-demo (5 targets lost, a new context, the demo goes on);
  screenshots in `runs/gles-backend/p3-phone-life/`.
- [x] 4.4 Measure flips/s, ms/frame and the readback ms against the CPU
  renderer's 3.4 fps and about 300 ms. Record them in TASKS.
  *P3:* a `[gles] present #N` line every 300 flips gives flips/s, ms a flip,
  p95 and the readback. Demo 16.5 to 23.9 flips/s (CPU 0.82), 42 to 61 ms a
  flip, p95 54 to 79 ms; title and menus about 58 flips/s, 17 ms. The
  readback is about 6.2 ms a frame: over D9's 3 ms, so P5 is due. TASKS
  is the orchestrator's.
- [x] 4.5 After the user's decision (Open question 9):
  `pb_backend_default()` returns `gles` on `__ANDROID__` in a GLES build, with
  cpu as the fallback; the manifest moves to `glEsVersion 0x00030000`; and
  the orchestrator applies D12's CLAUDE.md wording.
  *P3:* done on the toolkit branch (`pb_backend_default`, its test, the
  `RECOMP_PB_BACKEND` rows); the CLAUDE.md wording is already applied. On
  the phone, an unset key now runs gles. **Left for the blinx `android`
  branch:** its `packaging/android/launch.env.default.android` still ships
  `RECOMP_PB_BACKEND=cpu` ("the only backend on Android until the OpenGL ES
  one"), which wins over the build default; drop that line (and its comment)
  when the GLES build lands there.

## 5. P4: Mali performance (5-10 d; one change at a time, each measured on the phone)

- [x] 5.1 GPU timer queries (`EXT_disjoint_timer_query`) into `nv2a_pb_cost`;
  a state-call audit per flip.
  *P4* (toolkit 31920327, 7666da93): `RECOMP_TRACE=flip,pb_cost` adds a GPU
  timer from flip to flip, the gles on_draw stages, the visibility tests'
  own GL time, the readback split and GL calls by kind. Demo flips
  2700-3300 (`p4-prof0/1`): wall 62 ms = walk 61; the GPU only 18.5 ms.
  Decode 32 ms, of it the tests' begin 9.4 (zeroing the counter), result
  map 9.7 and close 2.6; on_draw 23; present 5.9. The walker, not the GPU,
  is the limit.
- [ ] 5.2 Persistent rings under `EXT_buffer_storage`; depth and stencil
  `glInvalidateFramebuffer` at pass end when not read later.
  *P4:* the rings are done; the invalidate is open. The visibility counters
  are mapped once and never zeroed, a test reading the difference
  (d4cd8699): 61.7 -> 46.3 ms a flip. The vertex ring is mapped once
  (f92ba954): map calls 2200 -> 2 a flip, 46.3 -> 43.7 ms. A VAO cache cut
  layout calls 1525 -> 135 a flip and saved no time, so it was dropped. The
  invalidate saves GPU bandwidth, and the GPU is not the limit (5.7's
  smaller depth bought 0.5 ms of GPU and nothing in flips/s); it waits for
  a pass planner that knows the next use.
- [x] 5.3 The program-binary cache verified across launches, a prewarm list
  from 1.3's keys, and `KHR_parallel_shader_compile` if present.
  *P4* (821f8aa1, `RECOMP_GLES_CACHE`): binaries through `shader_cache`,
  keyed by the driver strings and both texts; a text known to compile is
  compiled only when a link is needed after all. Second launch: 75 of 75
  programs from the cache, compiles 3519 -> 68 ms in flips 1500-1800, the
  worst flip's compile 2512 -> 46.5 ms. No prewarm list: the cache already
  covers every launch after the first, and a list would only move the first
  launch's 6.5 s. `KHR_parallel_shader_compile` is not on the phone.
- [x] 5.4 Native vertex streams through a shared stream planner in
  `nv2a_backend_common` (D3D11 adopts it later; gated like 2.1 if it touches
  D3D11).
  *P4:* open. The CPU vertex fetch into the ring is 4.9 ms of a 39 ms demo
  flip (`p4-ahb`), the largest on_draw stage after glDrawElements' own 6.2 ms;
  the next item for the 30 flips/s target, and a shared change.
  *P4 continued* (toolkit 1c530243, ctest `vstream_plan`,
  `RECOMP_DEBUG=gles_streams=f4` for the old path): gles draws the guest's
  own formats; every rd12 and demo draw is one copy of the guest block.
  Traced streams stage demo 4.9 -> 3.9 ms, rd12 10.0 -> 7.5 ms; untraced
  flips/s unchanged (demo 27.9 both, rd12 15.3/15.2): the ring write was
  only 0.34 ms, the rest was the per-mark clock. Kept: it is the shared
  layout D3D11 will adopt, and it costs nothing. D3D11 and Metal do not
  call it yet. What paid was elsewhere (design "P4 continued"): the SDL
  poll sentinel (ff8c04f1) and the guest workers' placement (13cf962c).
- [ ] 5.5 A cheaper per-flip rehash (shared; Metal goldens if it changes shared
  code).
  *P4:* measured, not changed. About 35 rehashes, 2.5 MB at ~3.3 GB/s:
  0.75 ms of a 39 ms demo flip on the phone. The hash is already a four-lane
  FNV, and texture packs are keyed by its value, so a faster function would
  break them; a dirty-page scheme is not worth 2%.
- [ ] 5.6 The tracker item ETC2/ASTC pack uploads at `tex_make`'s format switch.
  *P4:* not started: texture upload does not matter in the demo, 8 to 26
  uploads per 300 flips in the demo (flips 2700-3900, `p4-ahb`) with no
  pack loaded.
- [x] 5.7 D24S8 behind a debug knob (off at stock), measured.
  *P4* (8dacc196, `RECOMP_DEBUG=gles_d24s8`): GPU 18.5 -> 18.0 ms a flip,
  44.3 -> 44.0 ms a flip; depth stays float.
- [x] 5.8 Check against the targets (Open question 8): flips/s, p95, the
  10-minute thermal drop, and compile hitches on a second launch.
  *P4* (design "P4 results", untraced `p4-thermal`): two of four met. Demo
  26.8 to 30.0 flips/s, mean 28.7 (target 30: no); p95 35.5 to 47.3 ms,
  4 of 7 windows over 40 (no); no thermal drop over 11 minutes, four demo
  passes at 28.7 each (yes); second-launch compile hitch 46.5 ms (yes).
  rd12, the snow stage (the stage select mod's route): 15.6 flips/s, 64 ms
  a flip, p95 77 since the texture cache went back to 256 entries
  (61fcbbc9; 5.3 flips/s before), no thermal drop over 11 minutes; both
  speed targets far off there.
  Open, found by the phone smoke and failing the same way at the P3 tip
  6688f43e: `nv2a_backend_smoke_lose` (the first scene, clear_quad, fails
  before the loss), `input_touch` (configure: cmake_minimum_required),
  `launch_env` (mkdtemp) and `memory_layout_posix` (ashmem early window).
  *P4 continued* (design "P4 continued"): demo 30.0 flips/s in every
  window, p95 33.9 to 34.7 (both met); rd12 22.6 flips/s, 44.2 ms, p95 48
  to 50 (both still off). The phone ctests at 13cf962c: 0 failed.
- [x] 5.9 rd12 to 30 flips/s (P4 continued; met with the Android
  settle default). Left a flip (traced,
  50.7 ms): on_draw 21.8 (glDrawElements 8.2 for 2266 draws, streams 5.3,
  bind 3.0, pixel shader key 2.3), decode 18.8, settle wait 8.1; GPU 29.6.
  Measured and dropped: one fence and barrier per report instead of per
  test (22.7 vs 22.6). Measured, not taken: `occ_settle_us=0` gives 26.0
  flips/s but settles every late test to a stale count; the user's call.
  Next: draw merging (2266 draws), the walker's decode.
  *P4, rd12* (design "P4, rd12"; toolkit eee8f9ca): merge deferral in
  the walker (f43dc3ca: draws 2120 -> 1258 a flip) and libmain bound
  with `-Bsymbolic-functions` (eee8f9ca): rd12 22.5 -> 24.9 and 25.0
  flips/s, 44.5 -> 40.0 ms, p95 48.7-50.5 -> 43.5-44.8; demo still 30.0,
  p95 33.9-34.2. Dropped: TLS local-dynamic (lld cannot link it),
  chunked vertex swizzle, no glFlush per report, walker on an A76. With
  `occ_settle_us=0` on top: 29.4 flips/s, p95 37.8-38.8 (the user's
  call). Lifecycle (5 HOME cycles, a rotation) passes. Still open: rd12
  flips/s and p95 at the stock settle; next the per-draw VAO and UBO
  binds and the walker's decode.
  *P4, rd12 continued* (design "P4, rd12 continued"; toolkit
  46f91812..4d8818af): transform and W-depth blocks memoized (UBO binds
  1919 -> 529 a flip), D3DCOLOR swizzle in the vertex program text,
  a stream count for the trace, an eight-key combiner memo. Cool and
  interleaved: rd12 25.0 -> 25.7 flips/s, 40.1 -> 39.0 ms, p95
  43.2-45.4 -> 42.2-44.2; demo 30.0, p95 33.8-34.2. Dropped: lazy GL
  occlusion query, ES 3.1 attribute format (VAO calls 2201 -> 883, no
  gain), skipping unused texture stages, a run buffer for decoded
  inputs, a CMP normal table (slower). With `occ_settle_us=0` on top:
  29.9 flips/s, p95 35.3-36.8 (both met; the user's call). Gates: phone
  @attract vs Metal mae 0.02, census 29466/26916; phone and Mac ctests
  0 failed; BLiNX 1 Metal byte-identical; macOS and Linux link. The GL
  levers are spent: at the stock settle what remains is the walker's
  decode and the settle wait. The phone throttled after about an hour
  of rd12 (with a box lying on it, found later); compare builds cool or interleaved.
  *P4, the walker and the Android settle* (design section of that name;
  toolkit ca3eaf25): the user's decision (2026-12-04): on Android
  the occlusion settle defaults to no wait (`NV2A_OCC_SETTLE_US_HOST` 0,
  desktop 8 ms; `occ_settle_us=N` still overrides; deterministic and
  golden runs name theirs). The trade: a late test reads its address's
  last count, so a flare can react about a frame late. Cool, untraced:
  rd12 29.9 flips/s (the 30 Hz cap), 33.4 ms, p95 36.2-37.6; demo 30.0,
  p95 33.8-34.1: both targets met. Deterministic @attract (explicit full
  settle) mae 0.02, census 29466/26916; three HOME/relaunch cycles pass.
  The walker's decode at the stock settle (uncapped, interleaved A/B):
  a pushbuffer prefetch in the scan (25.7/25.8 vs 25.7/25.7 flips/s) and
  a direct 16-bit merge list (25.5 vs 25.7) were both output-identical
  and both dropped for no gain; the decode is spread thin, no hot case.
  Settle budget on rd12 (traced, per flip of 42 reports): 0: 29.2-29.3
  flips/s, 31.6 settled stale, 1.75 changed; 1000: 28.0-28.8, 27, 1.7;
  2000: 27.9-28.1, 24, 1.6; 8000: 24.3-25.0, 5, 0.6 (design, P4 walker
  and Android settle).
  The two @attract timelines: the pad script's poll follows the walker's
  flip count, a host thread, so START at the intro lands a flip early or
  late (flip 147 or 148), on the Mac's Metal too; follow-up, no fix.
  Thermal: the 61 C throttle was with the phone covered; uncovered, the
  30-minute tries (`p4e-thermal30*`) ran into game overs, the title loop
  and other stages, so they are not a sustained result (in-stage rd12
  windows of `p4e-thermal30rd12` read 29.4-30.0, CPU peak 57.7 C);
  a sustained-load check stays open as a follow-up.

## 6. P5: zero-copy present (conditional; 4-12 d)

- [ ] 6.1 Only if 4.4 measures readback over about 3 ms/frame:
  `src/video/fb_present_gles.c`, a main-thread presenter sibling of
  `fb_present_metal.m`:
  - slot textures in a share group with the backend's context;
  - fenced publish;
  - the overlay lists drawn there;
  - the pause gate in `BackTexture`;
  - the window branch at `fb_present_sdl.c:1366`.

  The SDL renderer stays the fallback.
  *P4:* not due. The window readback is 0.75 to 0.9 ms a frame on the
  phone since the cached `AHardwareBuffer` readback (toolkit e5b82ad1).
  *Decision (the user, 2026-12-03):* done anyway, last, after the hot
  paths (5.4 and the per-draw cost) are exhausted. The phone stands for
  the average low-tier Android player, so the remaining ~1 ms a frame and
  the copy's memory traffic are worth taking there.

## 7. P6: parity and growth (each opt-in, off at stock)

- [x] 7.1 render.scale (capped by `GL_MAX_TEXTURE_SIZE`) and display.aspect
  (hor+), removing their "ignored on gles" lines.
  *Order (the user, 2026-12-04):* moved ahead of P5 (6.1), so the Android
  pre-launch screen can offer render scale and widescreen. Measure demo and
  rd12 on the phone at 1x, 2x and 16:9 Hor+, so the screen can recommend
  values for the low-tier player. Widescreen first (the user finds 1x good
  enough on the phone).
  *Done (toolkit a3852694):* scale, Hor+ (Metal's draw path through the
  shared rules, vertices decoded lazily for them), render.snap_2d and
  render.aniso. Scale is live from the menu; aspect is RESTART as on the
  other backends; a context loss reseeds at host size. The menu always
  saved both on Android: the backend dropped them at each flip. Stock
  frames unchanged (phone vs Metal mae 0.02, census 29466/26916); 2x, 16:9
  and 2x 16:9 match Metal at host size within mae 0.3. Phone costs and
  what the user's own 2x 16:10 config now shows: design.md, "P6: scale
  and aspect". Follow-up: under Hor+ the shared merge rule
  (`nv2a_merge_placed`) leaves rd12 34% more GL draws a flip, the main
  16:9 cost there.
- [x] 7.2 Exact occlusion counts: moved to P3 as 4.2a (the user,
  2026-12-03).
- [ ] 7.3 AO (GLSL twin of `NV2A_AO_MSL`, needs `EXT_color_buffer_float`), hex
  detile (GLSL `HEX`), aniso.
- [ ] 7.4 BLiNX 2 on the phone.
- [ ] 7.5 D13 refactors: the dialect-table emitter, then the render-target
  pool, texture cache and draw-plan extraction. Each is gated by
  byte-identical shader hashes plus full Metal, D3D11 and gles goldens.
