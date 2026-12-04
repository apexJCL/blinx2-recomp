## Context

- **Bases:**
  - Toolkit `posix-host/portability` **3565d5b7** (`3565d5b71779e6dfd4863a0651e5b1561f915227`).
  - This change builds on **`android/groundwork` 30a518a7** (merge base with
    the toolkit is f3d3d06a), in `wt/android/xboxrecomp`. That branch adds:
    - `pb_backend_built()`, `pb_backend_known()` (which lists `gles`) and
      `pb_backend_resolve_built()` (`src/platform/pb_backend.c:39-90`).
    - The reserved define `XBOXRECOMP_PB_GLES`. Nothing sets it yet, so a
      `gles` run is a cpu run, logged once.
    - A comment at `src/video/fb_present_sdl.c:1366-1371` marking where a
      gles window branch goes.
    - `tests/android_device.sh`, which pushes ctests over adb.
  - The groundwork's spec is blinx `openspec/changes/android-port/design.md`.
    Decision 9 covers the CPU renderer, the SDL renderer present and the GLES
    seam.
- **The phone** (Moto Edge 20 Lite, adb ZY22D6JDLV):
  - Mali-G57 MC3, two Cortex-A76 cores and six A55 cores.
  - Vulkan 1.1 on driver r32p1 (`driverVersion` 0x08001000).
  - No BC textures, no clip distances, no dual-source blending, no logic ops.
  - ETC2 and ASTC.
  - BLiNX 1 attract on the CPU rasteriser: about 3.4 fps, about 300 ms a frame.
  - `runs/android-probe/` holds only `moto-edge20lite-vkjson.json`. **No GL
    extension list has been captured.** The extension list in the maps comes
    from a MediaTek Genio Mali-G57 on driver r41p0, a newer driver, so every
    extension below is "probe, never assume".
- **What the backend plugs into.** `struct nv2a_pb_backend`
  (`src/kernel/nv2a_pb_state.h:382-448`) and the read-only state getters.
  Everything runs on the NV2A ack thread. Registration is one `#if` block per
  backend at `nv2a_pb_exec.c:7682-7693`.
- **What the two GPU backends share already** (`nv2a_backend_common.*`):
  - texel, stage and vertex decode (DXT is decoded on the CPU by both);
  - `nv2a_prim_to_list`;
  - every constant struct (`nv2a_ps_consts`, `nv2a_vp_consts` and
    `nv2a_wdepth_consts`, all float4/uint4, so std140-safe);
  - the hor+/scale math, RT ownership and alias rules, and the occlusion
    tracker `nv2a_occ` with its ops vtable;
  - present geometry, `nv2a_surf_pack_row`, and the blend, compare and stencil
    tables (NV2A state already holds GL enums);
  - `nv2a_merge_placed()` (`nv2a_backend_common.h:2618`). It is **already
    hoisted**; `metal_merge_placed` and `d3d11_merge_placed` are thin
    wrappers.

  Still copy-pasted between the two:
  - the 39-word combiner-key builder (`nv2a_pb_metal.m:~2597-2641`,
    `nv2a_pb_d3d11.c:3893-3961`);
  - the orchestration (`surface`, `tex_bind_body`, `rt_texture`, the on_draw
    decision body, flip sequencing).
- **Shaders.** One parser per stage (`d3d8_vsh_parse`,
  `d3d8_combiners_parse`) and one emitter per language. The MSL emitters are
  statement for statement the HLSL ones:

  | File | Lines |
  |---|---|
  | `d3d8_vsh_msl.c` | 420 |
  | `d3d8_combiners_msl.c` | 552 |
  | `d3d8_vsh_hlsl.c` | 556 |
  | `d3d8_combiners_hlsl.c` | 593 |

  Hash-locked by `tests/d3d8_msl_split`, `d3d8_hlsl_split` and
  `basic_shaders`. No GLSL emitter exists. `d3d8_gl.c` is an unrelated GL 3.3
  HLE path and is excluded on mobile.
- **Tools and disk on the Mac:**
  - `glslangValidator` is not installed.
  - 46 GB free against the 40 GB floor.
  - No native GLES on macOS.
  - ANGLE's Metal backend is ES 3.0 only, and building it costs several GB.
- **Goldens.** `xboxrecomp-cli/src/xboxrecomp_cli/golden_run.py:76` has
  `BACKENDS = ("metal", "cpu")`. Frames are guest-memory dumps taken through
  `sync_guest`.

## Goals / non-goals

**Goals:**
- BLiNX 1 attract on the phone rendered on the GPU, logged `[GPU] gles`, with
  frames matching the Metal or CPU references within a gles tolerance.
- A measured speed-up over 3.4 fps, then the P4 targets.
- A backend that compiles on the Mac and runs headless under Mesa (llvmpipe
  and radeonsi), in both full and Mali-masked caps modes, so most bugs are
  found off the phone.
- No change to stock behaviour, Metal or D3D11 output, or any golden reference.

**Non-goals:**
- A Vulkan backend.
- Run-time texture transcoding.
- ANGLE as a gate.
- librashader on GLES.
- Enhancement parity before P6.
- Replacing the SDL renderer present before it measures too slow.

## Decisions

### D1. Shape: a Metal-shaped backend, `writes_back=1`

The backend copies Metal's model, not D3D11's:
- lazy write-back with `sync_guest` (dumps, goldens, texture decode over a
  dirty target, eviction, overlap, guest blits);
- targets seeded from guest bytes (`rt_seed`);
- presentation outside the backend.

Why:
- the headless goldens and `nv2a_backend_smoke` work unchanged;
- context loss is recoverable from guest memory (D10);
- the SDL presenter keeps the overlay and touch (D9).

D3D11's "never write back" model would need its own dump plumbing and a
backend-drawn overlay.

Function names and their order mirror `nv2a_pb_metal.m`:
- `surface`, `rt_grow`, `rt_seed`, `zonly_surface`, `depth_target`;
- `tex_bind_body`, `tex_make`, `rt_texture`, `rt_window_copy`;
- `gles_on_draw`, `gles_flip`, `present_target`, `present_extent`;
- `rt_sync`, `write_back`, `occ_*`, `blit_gpu`, `scale_drop`.

A fix to a Metal function maps to the GLES one by name. Each such function
carries a one-line `/* twin of nv2a_pb_metal.m <name> */`, which also scopes
the later hoist (D13).

### D2. API: GLES 3.0 core floor, probed extensions, and why not Vulkan

**The floor is GLES 3.0 core.** It covers:
- UBOs;
- `GL_DEPTH32F_STENCIL8`;
- sampler objects;
- `glBlitFramebuffer` and `glInvalidateFramebuffer`;
- fences;
- `glMapBufferRange` (UNSYNCHRONIZED);
- `GL_TEXTURE_SWIZZLE_*`;
- 32-bit indices;
- program binaries.

**Optional features** are probed into `struct gles_caps`. Each has a cheap
fallback:

| Feature | Use | Fallback |
|---|---|---|
| ES 3.2 or `EXT/OES_copy_image` | `glCopyImageSubData` for grow, self and window copies | `glBlitFramebuffer` |
| ES 3.2 or `EXT/OES_texture_border_clamp` | `CLAMP_TO_BORDER` with any colour (better than Metal's three) | clamp to edge, logged once |
| `EXT_clip_control` | clip z in [0,1] (D6) | `z' = 2z - w` |
| `EXT_texture_filter_anisotropic` | `render.aniso` | off |
| `EXT_buffer_storage` | persistent rings (P4) | `glMapBufferRange` UNSYNCHRONIZED with fences |
| `EXT_disjoint_timer_query` | GPU time in `nv2a_pb_cost` (P4) | none |
| `KHR_parallel_shader_compile` | async link (P4) | none |
| `EXT_color_buffer_float` | AO's RG32F targets (P6) | AO is a gap |
| ES 3.1 plus fragment SSBOs | exact occlusion counts (P6) | boolean occlusion (D8) |

The debug sub-key `RECOMP_DEBUG=gles_caps=mali` masks the caps to the phone's
probed set, and `gles_caps=floor` masks them to bare 3.0. Mesa can then run
the narrow paths. The `mali` preset is written from P0's real
`gles-caps.txt`, not from the r41 list.

**Why not Vulkan 1.1.** It would close GLES's gaps: exact occlusion counts,
explicit load and store ops, and a pipeline cache. It costs:
- a backend the size of D3D11's;
- explicit memory and synchronisation;
- a SPIR-V path in the APK;
- the old Mali Vulkan driver's bugs.

dxvk-native still cannot use it (DXVK needs 1.3). Revisit only if P4 shows
GLES per-draw driver overhead capping flips/s, or the boolean occlusion is
visibly wrong (Open question 11).

### D3. Loader, context and host layer

- **Loader.** glad 2, generated once and vendored: gles2 3.0 plus the
  extensions above, and EGL 1.4 plus `KHR_surfaceless_context`,
  `KHR_create_context` and `EXT_create_context_robustness`. The Khronos
  headers are vendored under `third_party/khronos/` with their licence files.
  `gles_host.c` `dlopen`s `libEGL` (`libEGL.so` on Android and Linux) and
  resolves through `eglGetProcAddress`. Nothing links GLES or EGL, so:
  - the backend **compiles and links on the Mac** with
    `-DXBOXRECOMP_PB_GLES=ON` (a real build gate);
  - at run time on the Mac, init fails cleanly, so the backend logs one line
    and stays on cpu, and the EGL ctests exit 77;
  - the same binary shape works on Android, Mesa and, should it ever be
    needed, ANGLE.
- **Context.** The backend owns its own EGL display and an ES 3 context. The
  surface is `EGL_NO_SURFACE` via `KHR_surfaceless_context`, or a 1x1 pbuffer
  as the fallback. It is created and made current on the ack thread at
  registration, and never touched by another thread. It does not share with
  the SDL renderer's context and does not touch the window.
- **Host layer.** `gles_host.h` mirrors the non-window half of
  `d3d11_host.h`: clocks, yield, the compiler id (`GL_VENDOR|GL_RENDERER|GL_VERSION`
  for the shader cache), and the lifecycle hook. The backend includes only the
  API-free headers (`d3d8_vsh_parse.h`, `d3d8_combiners_parse.h`).
- **Build.** `src/d3d/CMakeLists.txt` adds `nv2a_pb_gles.c`, `gles_host.c`,
  the emitters (which build on every host, as the MSL ones do) and glad under
  `XBOXRECOMP_PB_GLES`. The option defaults OFF; the Android target turns it
  ON. Registration is a third block in `nv2a_pb_exec.c`:
  `#ifdef XBOXRECOMP_PB_GLES` → `nv2a_pb_gles_register_from_env()`. It checks
  `pb_backend_is("gles")` and, on any init failure, logs one `[GPU]` line and
  stays on cpu, as Metal's does (`nv2a_pb_metal.m:5990-6004`).

### D4. Channel order and storage

GL memory holds guest byte order:
- **Colour targets and uploads** are `GL_RGBA8` storage holding BGRA bytes.
  Every texture and every render target gets `GL_TEXTURE_SWIZZLE_R=BLUE` and
  `SWIZZLE_B=RED`.
- **Sampling.** A shader sampling a texture or a target sees true RGBA. Render
  targets need the same swizzle as uploads: a target holds BGRA bytes, so
  sampling it with the identity swizzle would swap R and B.
- **Output.** Fragment outputs write `.bgra`. The colour mask and the blend
  constant swap their R and B, and so do clear colours.
- **Readback.** `glReadPixels(GL_RGBA, GL_UNSIGNED_BYTE)` then returns guest
  byte order (X8R8G8B8 in memory), which is also the presenter's XRGB8888. No
  CPU swizzle anywhere.
- **Guest 16-bit surfaces** are stored as 32-bit and packed on write-back
  through `nv2a_surf_pack_row`, as Metal does.

`EXT_texture_format_BGRA8888` is not used: it is not reliably
colour-renderable with `glTexStorage` in ES3.

### D5. Y and depth

- **Y.** Every target is rendered upside down: the vertex epilogue negates
  clip y, and `glFrontFace` is inverted. FBO row 0 is then guest row 0. Scissor
  y, `gl_FragCoord.y`, `glReadPixels` rows, render-target UVs and copy offsets
  all use guest rows with no flip anywhere. `nv2a_snap_uv` and hex read
  `gl_FragCoord`, and P1 checks that `dFdy` users stay sign-safe.
- **Depth.** Always `GL_DEPTH32F_STENCIL8`, so z stays normalised float like
  the CPU oracle and Metal. It is sampleable for shadow maps with
  `GL_TEXTURE_COMPARE_MODE` and `sampler2DShadow`. D24S8 is a P4 knob only,
  and not at stock.
- **Depth clamp.** GLES has none. This matches D3D11 and Metal, which clip at
  near and far.

### D6. Clip-space z: a compile-time define

Without `EXT_clip_control`, the vertex epilogue emits `z' = 2z - w`. With it,
the backend calls `glClipControl(GL_LOWER_LEFT, GL_ZERO_TO_ONE)` once and the
epilogue leaves z alone. The choice is a `#define NV2A_GLSL_CLIP01` in the
shader prologue and part of the program-cache key.

No shared constants struct changes. A `clip_mode` field in `nv2a_vp_consts`
padding would touch a struct Metal and D3D11 share, so it is ruled out. The
z remap loses some precision near the far plane, and the gles golden tolerance
(D11) absorbs it. P0 records whether the phone has `EXT_clip_control`.

### D7. Shaders: GLSL ES twins of the MSL emitters

- **Files.** `d3d8_vsh_glsl.c`, `d3d8_combiners_glsl.c`, `d3d8_glsl.h` and
  `nv2a_basic_glsl.h` (vs_pass, fs_basic, clears and the snap variants). Each
  file opens with "statement for statement `d3d8_*_msl.c`".
- **Header.** `#version 300 es`, with `precision highp float; precision highp
  int; precision highp sampler2D;` (and the other sampler types) in **every**
  stage. Mali's mediump is real fp16 and would move pixels.
- **Translation rules:**
  - Component-wise compares use `equal()` with `mix(a, b, bvec)`; GLSL's `==`
    on vectors returns a single bool.
  - NaN and inf tests use `floatBitsToUint`.
  - `saturate` becomes `clamp`, `frac` becomes `fract`, `ddx` becomes `dFdx`.
  - Relative `c[a0+N]` indices are clamped to [0,191]; an out-of-range UBO
    index is undefined in GLSL.
  - The LOD bias is the `texture(s, uv, bias)` argument, as in Metal; GLES has
    no sampler LOD bias.
  - `gl_PointSize` is written for points.
  - The W-buffer variant writes `gl_FragDepth`.
  - `discard` is emitted only in programs whose key has alpha test or clip
    kill. Programs without it keep Mali's Forward Pixel Kill and early ZS.
- **No fast-math switch.** GLSL ES has none. The emitters avoid
  fma-sensitive forms as the MSL ones do, and residual differences go into the
  gles tolerance.
- **ABI.**
  - Vertex inputs are interleaved float4 attributes, stride `nf4*16`, at most
    16 (exactly GLES's minimum).
  - `c[192]` is a 3 KB std140 UBO.
  - `nv2a_vp_consts`, `nv2a_ps_consts` and `nv2a_wdepth_consts` are UBOs
    holding the shared C structs as they are.
  - One program per (VS key × FS key × clip define).
- **Key hoist (shared).** `nv2a_ps_key_build()` in `nv2a_backend_common` takes
  the 39-word key builder that Metal (`:~2597-2641`) and D3D11 (`:3893-3961`)
  copy. Both call it with byte-identical output, which the HLSL and MSL hash
  tests prove.
- **Parity test.** `tests/d3d8_glsl_split` hash-locks the GLSL text for the
  same pseudo-random programs as the MSL test. A **key-bit parity test** walks
  every combiner-key bit and VS flag and checks that each emitter changes its
  text for it. A feature added to one emitter and not the others then fails a
  ctest, not a golden.
- **Compile checks:**
  - glslang on the Mac (`-S vert/frag`, ES profile), if the user approves the
    install;
  - Mesa on Linux;
  - the real Mali compiler on the phone, which is the P1 acceptance.
- **Cache.** `glGetProgramBinary` and `glProgramBinary` with
  `GL_PROGRAM_BINARY_RETRIEVABLE_HINT`, through the existing `shader_cache.c`:
  - compiler = `GL_VENDOR|GL_RENDERER|GL_VERSION` (Mali's version string names
    the driver build);
  - target = `glsl-es-300`;
  - the source is VS+FS text plus the defines;
  - the blob carries a 4-byte `binaryFormat` prefix.

  A failed `glProgramBinary` (driver update) counts as a miss. Android's
  `EGL_ANDROID_blob_cache` also warms second launches for free. A prewarm list
  and `KHR_parallel_shader_compile` come in P4.

### D8. Draw path, state, textures, occlusion

- **Draws.**
  - The `gles_on_draw` order is `metal_on_draw`'s, call for call, through the
    same shared helpers.
  - Vertices are expanded to float4 on the CPU (`nv2a_vtx_decode`), so GLES's
    missing BGRA and packed normal formats do not matter.
  - Indices come from `nv2a_prim_to_list` as 32-bit lists and are drawn with
    `glDrawElements(GL_UNSIGNED_INT)`.
  - Native vertex streams are a P4 item, through a shared stream planner.
- **Rings.**
  - The vertex, index and UBO rings are mapped with
    `glMapBufferRange(UNSYNCHRONIZED | INVALIDATE_RANGE)`.
  - Each segment gets a fence, and the writer waits only on overflow, as
    Metal's `flush(1)`.
  - UBO ranges respect `GL_UNIFORM_BUFFER_OFFSET_ALIGNMENT`.
  - `c[192]` is re-uploaded only when `nv2a_pb_vsh_consts_gen` moves.
- **State shadow.**
  - A D3D11-style shadow of the GL state machine (program, VAO, buffers,
    textures and samplers per unit, FBO, viewport, scissor, blend, depth,
    stencil, cull, polygon offset, masks).
  - It has a generation counter that is bumped whenever a GL name is deleted,
    because names are reused.
  - `CC_CALL`-style counters report GL calls per flip.
- **Fixed-function state.**
  - Blend, compare and stencil codes are already GL enums. Blend is dynamic
    (`glBlendFuncSeparate`, `glBlendEquation`, `glBlendColor`), and
    `GL_CONSTANT_ALPHA` is exact.
  - The signed adds 0xF005 and 0xF006 map as Metal's do.
  - `GL_FRONT_AND_BACK` cull is honoured.
  - Polygon offset uses `nv2a_depth_bias`.
- **Clears.** `glScissor` + `glClearBufferfv`/`fi` with the colour mask set
  for the clear, then the shadowed state is restored. A full clear also
  `glInvalidateFramebuffer`s what it clears, for Mali's tiler.
- **Passes.** One FBO per target and depth pair. The discipline is Metal's
  "one pass per target run". At pass end, depth and stencil are invalidated
  when the zeta is not read later (shadow maps and AO read it). Every FBO
  switch is a tile store and load on Mali, so `surface()` avoids needless
  switches.
- **Textures.**
  - Decoded on the CPU through `nv2a_tex_decode` to BGRA bytes and uploaded
    with `glTexStorage2D` plus `glTexSubImage2D` on a **new** texture name.
  - A changed texture is never updated in place, because that stalls or
    ghosts on Mali.
  - The cache key, hint table, LRU, per-flip rehash and stale marks are
    Metal's. `RENV_TEX_CACHE` defaults lower on Android, because RGBA8 is 4-8x
    the size of DXT.
  - Texture-pack BC entries take Metal's no-BC fallback (guest data).
  - ETC2/ASTC pack entries are the tracker item's, at `tex_make`'s format switch.
  - Samplers are sampler objects keyed like Metal's.
- **Render to texture.**
  - Self copies and window copies use `glCopyImageSubData`, or
    `glBlitFramebuffer` as the fallback.
  - Framebuffer fetch is a P4 option, not a dependency.
- **Occlusion.**
  - `nv2a_occ_ops` over `GL_ANY_SAMPLES_PASSED_CONSERVATIVE` queries, settled
    at poll and flip with fences.
  - Answers are boolean: visible gives the tracker's existing "visible"
    count, and hidden gives 0.
  - Titles that scale flares by count will differ until P6's exact counts.
  - P0's census says whether BLiNX 1 attract uses counts.
- **Scope in P2.** Only what P0's attract census shows is used. Everything
  else prints one "ignored on gles" line, beside the CPU lines in
  `nv2a_pb_exec.c:7704-7738` and in `enhance_menu.c`. That covers
  render.scale, display.aspect, overscan, textures.pack, tex_dump, AO, hex
  detile, aniso and present.shader. A config key is never silently a no-op.

### D9. Present: async readback first

- At the flip, `gles_flip` follows `metal_flip`'s order (present_target,
  present_extent, flush, occ settle).
- It then reads the presented target into one of two PBOs
  (`glReadPixels` into the PBO, then `glFenceSync`).
- It maps the PBO read on the **previous** flip once its fence has signalled,
  and hands those pixels to `xbox_FramebufferWindowPresentPixels`. That is one
  frame of latency, with no stall in steady state.
- `RECOMP_DEBUG=gles_present=sync` reads the current frame synchronously, for
  A/B and the first bring-up.

Why: the SDL renderer path keeps all of these with no new code:
- the overlay, the touch controls and the menu;
- the `xbox_HostGate` pause gate (inside `PresentPixels`);
- `RECOMP_WINDOW_SHOT`;
- the render-reset handling.

That is android-port Decision 9. The cost is about 1.2 MB a frame at 640x480,
measured in P3.

**P5, only if the readback measures over about 3 ms/frame.** Use a
main-thread GLES presenter, `src/video/fb_present_gles.c`, a sibling of
`fb_present_metal.m`:
- it owns the window and slot textures in a share group with the backend's
  context;
- the backend publishes a slot with a fence;
- it draws the frame and the overlay lists;
- the pause gate moves into its `BackTexture`.

This is preferred over lending the window to the ack thread (the D3D11 swap
model): that would lose the pause gate, need a backend-drawn overlay and touch
UI, and fight SDL's EGL backup on pause.

### D10. Lifecycle and context loss

- The backend registers a `host_lifecycle` hook (`xbox_HostLifecycleHook`, as
  Metal's iOS `gpu_lifecycle` does at `nv2a_pb_metal.m:377-392`).
  - **Suspend.** Write back every dirty target, `glFinish`, then
    `eglMakeCurrent(EGL_NO_CONTEXT)` on the ack thread, within the hook
    deadline.
  - **Resume.** Make the context current again.
- The context is surfaceless and never bound to the window. SDL's own EGL
  backup and restore on pause touches only the renderer's context, so the
  two do not fight.
- **Context loss.** The context is created with robustness where available.
  On loss, an `EGL_CONTEXT_LOST` or failed make-current, or a non-zero
  `glGetGraphicsResetStatus`:
  1. drop every object;
  2. create a new context;
  3. reseed targets lazily from guest memory, which is coherent because of the
     suspend write-back and lazy write-back;
  4. continue.

  If re-creation fails, demote to cpu with one line.
- `RECOMP_DEBUG=gles_lose=<flip>` forces a loss at a flip, for tests.

### D11. Tests and gates by host

- **Mac:**
  - build with `-DXBOXRECOMP_PB_GLES=ON`, compile only (EGL ctests exit 77);
  - `tests/posix_ctest.sh` 0 FAIL, including `d3d8_glsl_split`, the parity
    test, `pb_backend` with its flipped assert under the define, and the
    unchanged HLSL, MSL and `basic_shaders` hashes;
  - glslang validation, if installed.
- **Linux** (Deck on Mac-built binaries, or the Linux/Proton host):
  - `nv2a_backend_smoke` with `RECOMP_SMOKE_BACKEND=gles` on Mesa llvmpipe
    (`LIBGL_ALWAYS_SOFTWARE=1`) and radeonsi, each plain and with
    `RECOMP_DEBUG=gles_caps=mali`;
  - the BLiNX 1 gles goldens through the native-Linux golden recipe.
  - The smoke harness gets a backend-probe vtable (writebacks, blit stats,
    copy state, shown, host pixels) in place of its `#ifdef __APPLE__` Metal
    exports, and GLES exports the same probes.
- **Phone:**
  - `tests/gles_probe`;
  - smoke and the GLSL corpus compile through `tests/android_device.sh`;
  - an APK attract run.

  These run for every merge that touches gles files.
- **Metal and D3D11 goldens:** unchanged. They run only when shared renderer
  code changes (the P1 hoist, any `nv2a_backend_common` edit), plus the round
  sweep.
- **Goldens:**
  - always at stock resolution and frame rate;
  - references are never re-captured on gles;
  - `golden.json` gains a gles tolerance class, set from P2's Mesa runs and
    never wider than needed.

### D12. "Backends agree" (proposed CLAUDE.md wording)

The orchestrator applies this to CLAUDE.md; the branch does not edit it:

> Until the GLES backend passes its phone acceptance (gles-backend P3), it is
> an opt-in subset: its gaps are announced at run time and listed in TASKS,
> never merge blockers. After P3, GLES is a third GPU path: a behaviour change
> on D3D11 or Metal is mirrored on GLES or recorded as a follow-up in
> TASKS.md, and the gles goldens on Mesa join the renderer gates (or the round
> sweep when no Linux host is up).

### D13. Deferred refactors (named, not scheduled)

Kept as P6 follow-ups, to be done once three real copies show the seams:
- **B's dialect-table emitter.** One emitter per shader kind, driven by a
  table of type names, sampling forms, declarations, selects, bit casts and
  derivatives. It is gated by byte-identical HLSL and MSL hashes plus full
  Metal and D3D11 goldens.
- **The orchestration extraction:**
  - the render-target and depth pool over an ops table;
  - the texture-cache manager;
  - the draw plan (stage-loop decisions, hor+ placement, variant re-pick);
  - the stream planner (P4 needs it first).

  Same gate.

## Milestones and acceptance

- **P0, facts (1-2 d, no toolkit merge).**
  - `tests/gles_probe` writes `runs/android-probe/gles-caps.txt`:
    - version and renderer;
    - the full extension list;
    - limits: texture size, attributes, UBO alignment, fragment SSBO blocks,
      program binary formats;
    - whether a surfaceless context works.
  - A null-backend BLiNX 1 attract on the phone: flips/s and the
    `nv2a_pb_cost` split (walker, decode, rehash, vertex).
  - A Metal attract census on the Mac:
    - batches per frame and distinct VS and FS keys;
    - combiner features used;
    - render-to-texture, self-copy and write-back triggers;
    - occlusion use (counts or boolean);
    - decoded texture bytes per frame.
  - **Accept:**
    - the three outputs exist;
    - the caps file decides D2's `mali` preset and D6;
    - if the null backend runs under about 20 flips/s, the CPU-side work runs
      in parallel with P2 (Open question 7).
- **P1, hoist and emitters (4-5 d).**
  - **Accept:**
    - HLSL, MSL and `basic_shaders` hashes unchanged;
    - `d3d8_glsl_split` and the parity test pass;
    - the corpus compiles under glslang (if approved) and Mesa, and compiles
      and links on the phone;
    - Metal goldens pass (the hoist touches the renderer), with D3D11 in the
      round sweep.
- **P2, core backend offscreen (10-13 d).**
  - **Accept:**
    - the Mac build passes with GLES ON;
    - smoke passes on llvmpipe and radeonsi, plain and `gles_caps=mali`;
    - the BLiNX 1 gles goldens pass on Mesa;
    - a forced loss (`gles_lose`) recovers in smoke.
- **P3, phone bring-up (3-5 d).**
  - **Accept:**
    - the Android build has GLES ON, and smoke passes over adb;
    - attract runs with `[GPU] gles` in the log;
    - fb_dump frames pulled over adb match the Metal or CPU references within
      the gles tolerance;
    - 10 home/back cycles, a rotation and a forced loss recover;
    - flips/s and ms/frame are logged against 3.4 fps and about 300 ms.
  - Then the Android default flips to gles (Open question 9) and the manifest
    moves to `glEsVersion 0x00030000`.
- **P4, Mali performance (5-10 d), one measured change at a time.**
  - GPU timer queries into `nv2a_pb_cost`.
  - A state-call audit per flip.
  - Persistent rings, and depth invalidation.
  - The program cache with a prewarm list.
  - Native vertex streams through a shared planner.
  - A cheaper per-flip rehash.
  - The tracker item ETC2/ASTC uploads.
  - D24S8 behind a knob.
  - **Proposed targets (Open question 8):**
    - at least 30 flips/s, or the game's native rate;
    - p95 frame time under 40 ms;
    - under 25% drop from the 1-minute figure to the 10-minute figure
      (thermal);
    - no shader-compile hitch over 50 ms on a second launch.
- **P5, conditional (4-12 d).** The main-thread GLES presenter (D9), only if
  the readback costs over about 3 ms/frame.
- **P6, parity and growth:**
  - render.scale (capped by `GL_MAX_TEXTURE_SIZE`) and hor+;
  - exact occlusion counts (SSBO `atomicAdd` with `early_fragment_tests`,
    behind caps);
  - AO, hex detile, aniso;
  - BLiNX 2 on the phone;
  - D13.

  Each enhancement stays opt-in and off at stock.

## Alternatives judged

| Criterion | A: port Metal | B: shared IR first | C: mobile-first (base) |
|---|---|---|---|
| Days to phone attract | ~23-30 | ~22-31 (full Metal/D3D11 goldens on the critical path) | **~18-25** |
| Upkeep | weakest (three copies) | **best** | middle (parity test, twin notes) |
| Risk to existing goldens | lowest | highest (touches both emitters up front) | low (key hoist only) |
| Off-device testing | Mesa | needs ANGLE (disk) | **Mac compile, Mesa, forced loss** |
| Mali behaviour | sync readback | sync readback, late perf | **async readback, discard key bit, prewarm** |
| Correctness | right | wrong render-target swizzle | right, but its clip-z touched shared structs |

What was taken from the others:
- **From A:**
  - the clip-z define (D6);
  - Metal function naming (D1);
  - the explicit render-target swizzle (D4);
  - the phone-compile acceptance in P1.
- **From B:**
  - the staged "backends agree" (D12);
  - no gles re-capture;
  - the default flipping only after P3;
  - the deferred refactors (D13).

## Risks / trade-offs

- **The phone's driver (r32p1) lacks extensions seen on r41.** The 3.0 floor
  and per-feature fallbacks cover it. P0 measures it before any GL code, and
  the `mali` preset is built from the measured list.
- **Mali compiler bugs or slow compiles.** The P1 phone corpus compile finds
  the bugs early. The program-binary cache, `EGL_ANDROID_blob_cache` and the P4
  prewarm list cover the slow compiles.
- **The CPU side is the real bottleneck.** On an A76, walker, decode, rehash
  and float4 vertex expansion may cap flips/s below the targets with the GPU
  idle. P0's null run measures this first, and Open question 7 moves the
  CPU-side work earlier if so.
- **Boolean occlusion changes flare brightness.** The census checks attract's
  use, and P6 adds exact counts behind caps.
- **No fast-math control in GLSL ES.** Small diffs against the CPU oracle are
  expected. Gles has its own tolerance, and references are never re-captured.
- **Upside-down rendering bugs** (winding, `dFdy` sign, copy offsets). The
  smoke clip and grow cases and the Mesa goldens cover them before the phone.
- **Texture memory.** RGBA8 is 4-8x DXT. The cache is capped on Android, and
  the tracker item packs bring compressed formats.
- **A third backend's upkeep.** Twin naming, the parity test, D12 and the D13
  refactors bound it.
- **Lifecycle.** A second EGL context beside SDL's renderer is untested on this
  phone. P3's home/back, rotation and forced-loss cycles are the check.
- **Readback cost.** Measured in P3, with P5 as the fallback.
- **Branch base.** The backend sits on `android/groundwork` until that merges,
  so groundwork changes force rebases. Keep the GLES branch's edits to shared
  files small (registration, warnings, the smoke vtable).

## Decisions taken (the user, 2026-12-03)

The user adopted every recommendation below as written. That includes the
glslang install on the Mac (installed: Glslang 11:16.7.0) and the P4 targets.
The D12 wording is now in the workspace CLAUDE.md under "Backends agree".
The questions keep their numbering for reference.

1. **API floor: GLES 3.0 core plus probed extensions, or a 3.2 floor.**
   *Recommendation:* the 3.0 floor. The driver is old (r32p1), every fallback
   is cheap, and Mesa can test the narrow path. If P0 shows full 3.2, keep the
   floor but make the 3.2 paths the default.
2. **Textures: decode at upload, run-time ASTC/ETC2 transcode, or build-time
   packs.** *Recommendation:* CPU decode to RGBA8 at upload now, with mobile
   formats only through the tracker item build-time packs. No run-time transcode: it
   is too slow on an A76. Cap `RENV_TEX_CACHE` on phones.
3. **A shared shader front end first.** *Recommendation:* no. Write the GLSL
   emitter as an MSL twin with the parity test now, and unify the three
   emitters through a dialect table (D13) after attract runs on the phone.
   Doing it first adds 4-6 days plus full Metal and D3D11 golden gates to the
   critical path.
4. **Off-device test host.** *Recommendation:* Mesa on the Deck or the Linux/Proton host as
   the runtime gate, and glslang on the Mac for compile checks (a small
   user-space brew install: needs your OK). No ANGLE build: 46 GB free against
   the 40 GB floor.
5. **Present.** *Recommendation:* async readback first (D9). Build the
   main-thread GLES presenter only if the readback measures over about
   3 ms/frame.
6. **"Backends agree" amendment to CLAUDE.md.** *Recommendation:* adopt D12's
   wording. Until P3, gles is an opt-in subset; after P3, it is a third GPU
   path.
7. **What P0 does to the order.** *Recommendation:* if the null backend runs
   under about 20 flips/s, run the CPU-side work (decode, rehash, the tracker item
   packs, native streams) in parallel with P2, not after it.
8. **Phone performance targets.** *Recommendation:* adopt P4's numbers as
   written: 30 flips/s or native, p95 under 40 ms, under 25% thermal drop at
   10 minutes, and no compile hitch over 50 ms on a second launch.
9. **When gles becomes the Android default.** *Recommendation:* after the P3
   acceptance, with the CPU renderer as the fallback.
10. **Priority of exact occlusion counts.** *Recommendation:* a P6 item, unless
    the P0 census shows attract depends on counts.
11. **Vulkan 1.1 as the mobile path instead.** *Recommendation:* GLES now.
    Reconsider Vulkan only if P4 shows the driver's per-draw overhead capping
    flips/s.
