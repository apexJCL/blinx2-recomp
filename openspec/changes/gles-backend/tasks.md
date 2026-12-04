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

- [ ] 1.1 `tests/gles_probe`: a standalone EGL probe through the vendored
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
- [ ] 1.2 BLiNX 1 attract on the phone with `RECOMP_PB_BACKEND=null` and
  `RECOMP_TRACE=pb_cost`. Record flips/s and the walker, decode, rehash and
  vertex split. Repeat once with the CPU renderer as the baseline.
- [ ] 1.3 The attract census on Mac Metal (BLiNX 1):
  - batches per frame and distinct VS and FS keys;
  - which combiner features are used (stage modes, signed, YUV, hex, W-depth,
    shadow compare);
  - render-to-texture, self-copy and window-copy use;
  - write-back triggers;
  - occlusion use, and whether a count changes a visible result;
  - decoded texture bytes per frame.

  The output is the P2 scope list.
- [ ] 1.4 Record the results in TASKS and on the tracker item:
  - the `mali` caps preset (D2);
  - whether `EXT_clip_control` is present (D6);
  - whether the null run is under about 20 flips/s (Open question 7).

## 2. P1: key hoist and GLSL ES emitters (4-5 d)

- [ ] 2.1 Move the 39-word combiner-key builder into `nv2a_backend_common` as
  `nv2a_ps_key_build()`. Metal and D3D11 call it.
  - Gate: HLSL, MSL and `basic_shaders` hashes byte-identical; Mac build and
    ctests; Windows cross-build.
  - Metal goldens (BLiNX 1 and BLiNX 2). D3D11 in the round sweep, or native
    Windows if the PC is up on Windows.
- [ ] 2.2 `src/d3d/d3d8_glsl.h` and `nv2a_basic_glsl.h`: the prologue
  (`#version 300 es`, highp for float, int and every sampler type), the
  `D3D8_GLSL_*` helper macros twinned with the MSL ones (SNAP_UV, SNAP_2D,
  WDEPTH, CLIP_KILLS, CSC), vs_pass, fs_basic, fs_basic_snap and the clears.
- [ ] 2.3 `d3d8_vsh_glsl.c`, statement for statement `d3d8_vsh_msl.c`:
  - float4 attributes and the `c[192]` UBO;
  - clamped `a0` indices, `equal()`/`mix(bvec)` compares, `floatBitsToUint`
    NaN tests;
  - the epilogue with negated clip y and the `NV2A_GLSL_CLIP01` define (D6);
  - `gl_PointSize`.
- [ ] 2.4 `d3d8_combiners_glsl.c`, statement for statement
  `d3d8_combiners_msl.c`:
  - `texture(s, uv, bias)`, `textureGrad` and `sampler2DShadow`;
  - `.bgra` output;
  - `discard` only when the key asks;
  - `gl_FragDepth` for W.
- [ ] 2.5 `tests/d3d8_glsl_split`, hash-locked over the MSL test's programs.
  Plus a key-bit parity test over HLSL, MSL and GLSL: every key bit and VS flag
  changes each emitter's text. If glslang is approved (Open question 4), the
  test also runs `glslangValidator -S vert|frag` on the corpus and skips (77)
  when it is absent.
- [ ] 2.6 Compile and link the corpus on the phone (a mode of `gles_probe` that
  reads the corpus files) and under Mesa on the Deck. Driver errors become
  emitter fixes or TASKS notes.

## 3. P2: core backend, offscreen (10-13 d)

- [ ] 3.1 CMake option `XBOXRECOMP_PB_GLES` (default OFF): vendored glad (gles2
  3.0 plus the D2 extensions, and EGL) and the Khronos headers with licences
  under `third_party/`. Add `nv2a_pb_gles.c` and `gles_host.{h,c}`. EGL and
  GLES are `dlopen`ed, nothing links them, and the Mac build with ON passes.
- [ ] 3.2 `gles_host`:
  - surfaceless EGL context (pbuffer fallback) with robustness where present,
    current on the ack thread;
  - `struct gles_caps` and the `RECOMP_DEBUG=gles_caps=mali|floor` masks;
  - the compiler id for `shader_cache`.
- [ ] 3.3 Registration block in `nv2a_pb_exec.c` (`:7682-7693`) and the
  "ignored on gles" lines (`:7704-7738`, `enhance_menu.c:484` and `:3135`).
  `tests/pb_backend` asserts `pb_backend_built("gles")` under the define and
  `!` without it.
- [ ] 3.4 Render targets and depth (D4, D5):
  - RGBA8 with the R/B swizzle, and `DEPTH32F_STENCIL8`;
  - `surface`, `rt_grow`, `rt_seed` and `zonly_surface` (twins of Metal's);
  - clears through scissored `glClearBuffer*` with invalidation on full clears.
- [ ] 3.5 Rings with per-segment fences; the UBO ring (`c[192]` uploaded on
  `consts_gen` only); programs keyed VS × FS × clip define; the state shadow
  with its generation counter and per-flip call counts.
- [ ] 3.6 `gles_on_draw` in `metal_on_draw`'s order:
  - float4 vertex expansion;
  - `nv2a_prim_to_list` with 32-bit indices;
  - dynamic blend, depth, stencil, cull and polygon offset;
  - samplers;
  - only the features 1.3 lists. The rest log "ignored on gles".
- [ ] 3.7 The texture cache (a new texture name per change, the hint table,
  LRU, per-flip rehash, stale marks), the no-BC pack fallback, and a lower
  `RENV_TEX_CACHE` default on Android.
- [ ] 3.8 Render to texture (`rt_texture`, self and window copies through
  `glCopyImageSubData` or `glBlitFramebuffer`), shadow-map depth sampling, and
  `blit_gpu` with `on_blit`.
- [ ] 3.9 Lazy write-back and `sync_guest` (`rt_sync`, `write_back`,
  16-bit packing); boolean occlusion through `nv2a_occ_ops`.
- [ ] 3.10 Present (D9): the async double-PBO readback into
  `xbox_FramebufferWindowPresentPixels`, and `RECOMP_DEBUG=gles_present=sync`.
  Lifecycle (D10): the `host_lifecycle` hook, rebuild and reseed on loss, and
  `RECOMP_DEBUG=gles_lose=<flip>`. `cat/docs/env.md` rows for the three
  sub-keys.
- [ ] 3.11 CLI: `golden_run.py` `BACKENDS` gains `gles`. Add a gles tolerance
  class in `golden.json` handling. Check, and extend where needed, the
  native-Linux golden recipe so `RECOMP_PB_BACKEND=gles` runs on the Deck or
  the Linux/Proton host. `uv run pytest tests` and ruff.
- [ ] 3.12 `nv2a_backend_smoke`: a backend-probe vtable in place of the
  `#ifdef __APPLE__` Metal lookup, and the GLES exports of the same probes.
  Run `RECOMP_SMOKE_BACKEND=gles` on Mesa llvmpipe and radeonsi, each plain
  and with `gles_caps=mali`, including a `gles_lose` case.
- [ ] 3.13 The BLiNX 1 gles goldens on Mesa, at stock. Set the gles tolerance
  from these runs, no wider than needed. Record the verdicts and flips/s in
  TASKS.

## 4. P3: phone bring-up (3-5 d)

- [ ] 4.1 blinx: the Android build with `-DXBOXRECOMP_PB_GLES=ON`. Smoke and the
  corpus compile pass over adb (`tests/android_device.sh`).
- [ ] 4.2 BLiNX 1 attract with `RECOMP_PB_BACKEND=gles`: `[GPU] gles` in the
  log; fb_dump frames pulled over adb to `runs/gles-backend/` match the Metal
  or CPU references within the gles tolerance.
- [ ] 4.3 Lifecycle on the phone: 10 home/back cycles, a rotation and a
  `gles_lose` forced loss, each recovering with a correct frame.
- [ ] 4.4 Measure flips/s, ms/frame and the readback ms against the CPU
  renderer's 3.4 fps and about 300 ms. Record them in TASKS.
- [ ] 4.5 After the user's decision (Open question 9):
  `pb_backend_default()` returns `gles` on `__ANDROID__` in a GLES build, with
  cpu as the fallback; the manifest moves to `glEsVersion 0x00030000`; and
  the orchestrator applies D12's CLAUDE.md wording.

## 5. P4: Mali performance (5-10 d; one change at a time, each measured on the phone)

- [ ] 5.1 GPU timer queries (`EXT_disjoint_timer_query`) into `nv2a_pb_cost`;
  a state-call audit per flip.
- [ ] 5.2 Persistent rings under `EXT_buffer_storage`; depth and stencil
  `glInvalidateFramebuffer` at pass end when not read later.
- [ ] 5.3 The program-binary cache verified across launches, a prewarm list
  from 1.3's keys, and `KHR_parallel_shader_compile` if present.
- [ ] 5.4 Native vertex streams through a shared stream planner in
  `nv2a_backend_common` (D3D11 adopts it later; gated like 2.1 if it touches
  D3D11).
- [ ] 5.5 A cheaper per-flip rehash (shared; Metal goldens if it changes shared
  code).
- [ ] 5.6 The tracker item ETC2/ASTC pack uploads at `tex_make`'s format switch.
- [ ] 5.7 D24S8 behind a debug knob (off at stock), measured.
- [ ] 5.8 Check against the targets (Open question 8): flips/s, p95, the
  10-minute thermal drop, and compile hitches on a second launch.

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

## 7. P6: parity and growth (each opt-in, off at stock)

- [ ] 7.1 render.scale (capped by `GL_MAX_TEXTURE_SIZE`) and display.aspect
  (hor+), removing their "ignored on gles" lines.
- [ ] 7.2 Exact occlusion counts: an SSBO `atomicAdd` with
  `layout(early_fragment_tests)` in ZPASS draws, behind caps (ES 3.1 and
  fragment SSBOs).
- [ ] 7.3 AO (GLSL twin of `NV2A_AO_MSL`, needs `EXT_color_buffer_float`), hex
  detile (GLSL `HEX`), aniso.
- [ ] 7.4 BLiNX 2 on the phone.
- [ ] 7.5 D13 refactors: the dialect-table emitter, then the render-target
  pool, texture cache and draw-plan extraction. Each is gated by
  byte-identical shader hashes plus full Metal, D3D11 and gles goldens.
