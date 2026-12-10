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
  - BLiNX 1 on the CPU rasteriser: about 3.4 fps in the movie and menus, but
    **0.82 flips/s in the attract demo** (P0, 1.2 s a frame).
  - GLES: **OpenGL ES 3.2** `v1.r32p1-01eac0`, GLSL ES 3.20, surfaceless
    contexts, no `EXT_clip_control`, no clip distances, no dual-source blend,
    no `KHR_parallel_shader_compile`; the full list is P0's
    `runs/android-probe/gles-caps.txt` (P0 results, below). The r41p0 list
    the maps used is superseded by it.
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
| ES 3.1 plus fragment SSBOs | exact occlusion counts (P3) | boolean occlusion (D8) |

The debug sub-key `RECOMP_DEBUG=gles_caps=mali` masks the caps to the phone's
probed set, and `gles_caps=floor` masks them to bare 3.0. Mesa can then run
the narrow paths. The `mali` preset is written from P0's real
`gles-caps.txt`, not from the r41 list:
- **on:** ES 3.2 core (copy image, border clamp), ES 3.1 fragment SSBOs,
  `EXT_buffer_storage`, `EXT_texture_filter_anisotropic` (16x),
  `EXT_disjoint_timer_query`, `EXT_color_buffer_float` and `_half_float`,
  framebuffer fetch (`EXT_` and `ARM_`, P4 only), program binaries (one
  format, 0x8F61);
- **off:** `EXT_clip_control`, `EXT_clip_cull_distance`, `EXT_depth_clamp`,
  `KHR_parallel_shader_compile`, `EXT_blend_func_extended`, BC (S3TC, RGTC,
  BPTC), `EXT_polygon_offset_clamp`, `EXT_texture_norm16`, logic op,
  `EGL_ANDROID_blob_cache`.

The phone has full ES 3.2, so per decision 1 the floor stays 3.0 and the
3.2 paths are the default where 3.2 is present.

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
(D11) absorbs it. **P0: the phone has no `EXT_clip_control`**, so its path
is the `z' = 2z - w` epilogue. Mesa has the extension, so off-device the
phone's path runs only under `gles_caps=mali`, and both P2 smoke modes stay
required.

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
  - **Exact counts (P3, behind a caps check).** Where ES 3.1 and fragment
    SSBOs are present (the phone has 35 blocks), a ZPASS draw binds a
    `uint` counter SSBO and its fragment shader adds
    `layout(early_fragment_tests) in;` and one `atomicAdd` per fragment that
    passed depth and stencil. The program key gains an `occ_count` bit, so
    other draws keep Mali's early ZS and Forward Pixel Kill untouched. The
    counter is read back at poll and flip with the same fences, and the
    tracker gets the real count (scaled as Metal's visibility-result counts
    are).
  - **Fallback.** Without SSBOs (`gles_caps=floor`) the answers are boolean:
    visible gives the tracker's existing "visible" count, and hidden gives 0,
    logged once as a gap.
  - **P0: BLiNX 1 attract scales its lens flare and glare by the count.**
    With `RECOMP_DEBUG=occ_bool` (Metal and D3D11 hand the title visible or
    0, as these queries will) 43 of 75 demo frames differ from stock, against
    4 for stock against stock. The tracker's `boolean` flag
    (`nv2a_occ_set_boolean`) is what this backend sets on the fallback path
    only. This is why the exact counts moved from P6 to P3 (the user,
    2026-12-03): P3's phone acceptance requires the attract lens flare to
    match.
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
    - exact occlusion counts (SSBO `atomicAdd` with `early_fragment_tests`,
      behind the ES 3.1 fragment-SSBO caps check) are on, and BLiNX 1's
      attract lens flare and glare match the references in the demo frames
      (P0 showed boolean answers change 43 of 75 of them);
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
- **Boolean occlusion changes flare brightness.** The census showed attract
  uses the counts, so P3 adds exact counts behind caps and gates the phone
  acceptance on the lens flare; boolean answers remain only as the no-SSBO
  fallback.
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

## P0 results (2026-12-03)

Toolkit `gles/backend` 4f643304 (`tests/gles_probe`) and 3e907bb6
(`RECOMP_TRACE=pb_census`, `RECOMP_DEBUG=occ_bool`); runs in
`runs/android-probe/` and `runs/gles-p0/`.

- **Caps.** The phone: OpenGL ES 3.2 on r32p1, Mali-G57 MC3; surfaceless
  works; a robust lose-on-reset context can be made. Limits: texture 16383,
  32 attributes, UBO offset alignment 16, 64 KiB UBOs, 35 fragment SSBO
  blocks, 8 fragment atomic counters, 16 texture units a stage, 4x MSAA; one
  program binary format (0x8F61). Mediump float is fp16. ETC2 and ASTC
  (LDR and HDR), no BC. The `mali` preset is in D2. The same probe on the
  Deck (Mesa 26.1.2, radeonsi and llvmpipe): ES 3.2, surfaceless, clip
  control, clip distances, dual-source blend and parallel compile all
  present.
- **Null and CPU on the phone** (BLiNX 1 attract demo):
  - null: **29.9 flips/s**, the game's own 30 Hz cap; the walker decodes
    6105 batches (89 869 methods) in 8.7 ms a flip, ~8.1x the Mac's 1.07 ms;
    `SET_BEGIN_END` is 3.5 ms of it;
  - cpu: 0.82 flips/s, 1.2 s a flip in the rasteriser, 27 635 vertex-program
    runs a flip.
  - Projection for gles: walker 8.7 ms, plus Metal's on_draw CPU cost x8
    (~11 ms) and rehash (~0.9 ms), plus GL driver time on ~930 draws a flip:
    near or over a 33 ms frame.
  - **Open question 7: not under 20 flips/s, so the order is unchanged**;
    the projection makes P4's CPU items the likely limit, so P2 keeps GL
    calls per draw low from the start.
- **Census** (Mac Metal, demo):
  - 5902 batches and 943 API draws a flip;
  - 40 vertex programs and 12 combiner keys in the run, 24 and 8 a flip;
  - no fixed function, no basic shader;
  - stage modes none and 2D only;
  - 1 to 8 combiner stages;
  - used: fog, specular, stencil (39%), alpha test, blend (add, subtract),
    RGB-only colour masks, YUV CSC (movies), quads, inline arrays;
  - unused: cube, bump, dot, signed, hex, W-depth, float Z, shadow compare,
    polygon offset, clip kill, points and lines;
  - render to texture about 14 binds and 1.8 self copies a flip, no window
    copies;
  - no write-backs (lazy mode);
  - textures decoded: 2 KB a flip warm, 1 MB a flip of YUY2 in the title
    movie; DXT1, DXT3, DXT5, A4R4G4B4, A8R8G8B8;
  - 13.8 occlusion reports a flip, 91% zero, non-zero 1 to 119 214.
- **Occlusion counts matter** (D8). Recommendation: move the ES 3.1 SSBO
  exact counts (the phone has them) from P6 to P3, before the phone
  acceptance; otherwise P3 names the flare as a known gap. Adopted (the user,
  2026-12-03; Decision 10).

## P3 results (2026-12-03)

Toolkit `gles/backend` (the P3 commits after 3f07299e); runs in
`runs/gles-backend/p3-*`. The phone is the Moto Edge 20 Lite (Mali-G57 MC3,
r32p1) through the Pi; the Deck runs Mac-built Linux binaries under Mesa
26.1.2.

- **Exact occlusion counts (D8, 4.2a).** A counting variant of each program
  (`#version 310 es`; the fragment main wrapped and an `atomicAdd` after
  it, under `early_fragment_tests`) runs only inside a visibility test; each
  query owns a counter slot in one SSBO. On when `caps.frag_ssbo` and not
  `occ_bool`; `gles_caps=floor` keeps the boolean answers. Attract hits no
  inexact draw (a discarding program writing depth or stencil, or a W-buffer
  one).
  - **Smoke:** the occlusion case plus a new depth-tested one (an occluder
    hides 5000 of the 20000 pixels): 20000 and 15000 on llvmpipe and
    radeonsi (plain and `gles_caps=mali`), on Mali-G57 and on Metal;
    `gles_caps=floor` reads 65536 (boolean), as designed.
  - **What the title receives** (`RECOMP_TRACE=pb_census`, the run's occlusion
    summary at the same 300-flip windows, deterministic attract):

    | run | reports, zero | non-zero values |
    |---|---|---|
    | Metal | 5192, 4667 | 1..26082, 64+ distinct |
    | Metal `occ_bool` | 5170, 4645 | 65536 only |
    | gles radeonsi | 5104, 4580 | 1..26082, 64+ distinct |
    | gles radeonsi `gles_caps=mali` | 5148, 4624 | 1..26082, 64+ distinct |

    and in the phone's `@attract` run against Metal's: 351 and 286 against
    349 and 284 with the same 227..3844 in 49 distinct values; 7463 and
    6808 against 7441 and 6786, both 1..26082; both later reach 119214, the
    largest count of the demo, exactly.
  - **The lens flare and glare** (scene-matched: frames are not flip-aligned
    between hosts or gles runs, so a dump window of 61 flips around each
    Metal reference and the closest frame; mean abs error and bad pixels at
    tolerance 24, `p3w-best/`):

    | gles run | vs Metal 7600 | vs Metal 8500 | vs Metal `occ_bool` 7600 | vs Metal `occ_bool` 8500 |
    |---|---|---|---|---|
    | radeonsi, counts | 0.27, 0.1% | 0.31, 0.2% | 4.25, 8.8% | 2.30, 2.9% |
    | radeonsi `mali`, counts | 0.25, 0.0% | 0.30, 0.0% | 4.23, 8.8% | 2.29, 2.9% |
    | radeonsi, `occ_bool` | 4.07, 8.7% | 2.10, 2.6% | 0.24, 0.0% | 0.29, 0.0% |

    Counted gles matches Metal and boolean gles matches Metal's boolean run,
    each within the provisional gles floor (mae 3.0, bad 3%); P2's boolean
    look (the strong halo and the flare disc) is gone.
- **Phone acceptance:**
  - **Build and smoke:** pass (tasks 4.1).
  - **Attract:** `[GPU] RECOMP_PB_BACKEND=gles` on Mali, no compile or link
    error over the attract. In a deterministic `@attract` run the phone's
    frames line up flip for flip with Metal's: mae 0.02 and no bad pixels at
    flips 2300 and 2600 (`p3-phone-win/`), where the boolean Metal run is 2.76
    and 6.0% off at 2300 (the glare). Real-clock runs drift by flips on
    every host, so only deterministic frames are compared.
  - **Lifecycle:** 10 HOME and relaunch cycles, a rotation (landscape to
    reverse landscape and back; the app is `sensorLandscape`, so a portrait
    turn is not offered) and `gles_lose` mid-demo all recover with a correct
    frame. Each HOME logs the suspend (GPU finished, context released) and
    the resume.
  - **Speed** (real clock, `@attract`, `p3-phone-perf`):

    | | CPU (P0) | gles | P4 target |
    |---|---|---|---|
    | demo flips/s | 0.82 | 16.5 to 23.9 | 30 |
    | demo ms a flip | about 1200 | 42 to 61 (p95 54 to 79) | p95 under 40 |
    | title and menus | 3.4 fps | about 58 flips/s, 17 ms | - |

    The demo makes 5200 to 7500 GL calls a flip. The window readback costs
    about 6.2 ms a frame (max about 11): over D9's 3 ms, so **P5's
    main-thread presenter is due**. The demo misses the P4 targets by about
    2x; the P0 projection (walker 8.7 ms, on_draw x8, ~930 draws) put it
    near a 33 ms frame before driver time.
- **Mali driver issues:** none found. Every text compiles and links, the
  SSBO atomics and early tests behave as on Mesa, and `glProgramBinary`
  was not exercised (P4).
- **Default (4.5):** an Android GLES build now defaults to gles
  (`pb_backend_default`), CPU when no ES 3 context comes up. BLiNX 1's
  Android `launch.env.default` still pins `RECOMP_PB_BACKEND=cpu` and must
  drop it for the default to reach players (blinx `android` branch).

## P4 results (2026-12-03)

Toolkit `gles/backend` 31920327..e5b82ad1; runs in `runs/gles-backend/p4-*`.
Phone as in P3, real clock, `@attract`, BLiNX 1. One change at a time, each
measured in the demo (flips 2700-3300, then 3300-3900) with
`RECOMP_TRACE=flip,pb_cost`, which costs a few ms a flip itself; the
target check is untraced.

- **Where the time went (5.1, `p4-prof0/1`).** Wall 62 ms a flip = the
  walk, 61 ms; the GPU timer reads 18.5 ms. Decode 32 ms, of which the
  visibility tests 22 (begin 9.4, the zeroing of the counter slot; result
  9.7, its map; close 2.6); on_draw 23; present 5.9. The walker on the
  nv2a-ack thread is the limit, not the GPU.
- **The changes, in the order the data gave:**

  | change | commit | run | demo ms a flip (2700-3300) | flips/s |
  |---|---|---|---|---|
  | P3 (profiled) | - | `p4-prof0` | 61.7 | 16.3 |
  | visibility counters mapped once, never zeroed; a test reads the difference | d4cd8699 | `p4-occmap` | 46.3 | 21.6 |
  | the vertex ring mapped once (`EXT_buffer_storage`, persistent, coherent) | f92ba954 | `p4-ring` | 43.7 | 23.0 |
  | the program-binary cache (`RECOMP_GLES_CACHE`) | 821f8aa1 | `p4-pbc2` | 44.3 (no steady change) | 22.6 |
  | the window readback through cached `AHardwareBuffer`s | e5b82ad1 | `p4-ahb` | 39.2 | 25.5 |

  - The counters: the counted P3 tests mapped the SSBO slot to zero it and
    again to read it; now the buffer is mapped once (persistent) and a test
    keeps its slot's value at begin. Settle wait about 7 ms a flip. Frames
    unchanged (deterministic, below); the real-clock run settles more tests
    late at the 8 ms budget and amends them, as P3's design allows.
  - The ring: map calls 2200 -> 2 a flip.
  - **Dropped:** a VAO cache (layout calls 1525 -> 135 a flip, no time
    saved, `p4-vao`), a `CLIENT_STORAGE` pack buffer (Mali still maps it
    uncached, `p4-rdcache`),
    and `KHR_parallel_shader_compile` (not on the phone).
  - **The readback:** all of P3's 6.2 ms was the copy out of the pack
    buffer (`p4-rdsplit`), which Mali maps uncached for the CPU. On Android the frame is
    now blitted into one of two textures backed by `AHardwareBuffer`s
    allocated `CPU_READ_OFTEN` and read a frame later through the cache:
    6.1 -> 0.75 ms a frame, present 6.1 -> 1.1 ms. Other hosts keep the
    pack buffers; `RECOMP_DEBUG=gles_present=pbo` keeps them for A/B. A
    screencap mid-demo shows the frame upright with its colours.
  - **Measured, left alone:** D24S8 (5.7, `gles_d24s8`, `p4-d24`): GPU 18.5 -> 18.0
    ms, flips/s unchanged. The per-flip rehash (5.5): 0.75 ms a flip
    (about 35 textures, 2.5 MB). Texture uploads (5.6): 8 to 26 per 300
    demo flips. The depth invalidate (5.2's second half): GPU bandwidth,
    and the GPU is not the limit.
- **What is left in a demo flip** (`p4-ahb`, 39 ms traced): on_draw 18.3
  (glDrawElements' own CPU time 6.2 for about 1150 draws, the vertex fetch
  into the ring 4.9, bind 2.5, texture stages 1.9, pixel shader key 1.9),
  decode 11.5, the settle wait 7.1, present 1.1. The settle wait is the
  GPU's latency to finish a pass whose visibility result the title asked
  for (a flush already follows each report), so it falls only with less
  GPU work per pass. The next item for the target is 5.4 (native vertex
  streams, the 4.9 ms), a shared change.
- **Second launch (5.3, `p4-pbc1` -> `p4-pbc2`):** 75 of 75 programs from
  the cache. Flips 1500-1800: compiles 3519 -> 68 ms, the worst flip's
  compile 2512 -> 46.5 ms; flips 1800-2100: 2276 -> 48 ms, the longest flip
  1331 -> 100 ms. The longest flip left at the demo's start (567 ms) is
  the level load, not compiles. The first launch still compiles 6.5 s.
- **Frames:** deterministic `@attract` after each change, with the warm
  cache, the AHB readback and the 256-entry texture cache (`p4-ring-det`,
  `p4-pbc-det`, `p4-ahb-det`, `p4-tc256-det`):
  flips 2300 and 2600 against Metal mae 0.02, no bad pixels; 29466
  reports, 26916 zero, P3's census. From `p4-pbc-det` on, the check runs
  with a long settle wait (`occ_settle_us=1000000`): at the stock 8 ms a
  run can settle some tests late, and one did, its glare at 2300 then
  matching Metal's boolean run instead (mae 2.75, 0.02 at 2600), a timing
  difference P3's design accepts on a real clock.
- **Target check (5.8, untraced, `p4-thermal`):**

  | | P3 | P4 | target | met |
  |---|---|---|---|---|
  | demo flips/s (300-flip windows) | 16.5 to 23.9 | 26.8 to 30.0, mean 28.7 | 30 | no |
  | demo ms a flip | 42 to 61 | 33.3 to 37.3 | - | - |
  | demo p95 | 54 to 79 | 35.5 to 47.3 (4 of 7 windows over 40) | under 40 | no |
  | thermal drop at 10 min | - | none: each of the four demo passes in 11 min averages 28.7 | under 25% | yes |
  | compile hitch, second launch | 2512 ms | 46.5 ms | under 50 ms | yes |
  | window readback | 6.2 ms | 0.75 to 0.9 ms | - | - |
  | title and menus | about 58 flips/s | 59 to 60 | - | - |

  The battery read 30.4 C before and 31.0 C after the 11 minutes (the
  phone on the Pi's USB, in open air). Two demo windows already hold the
  game's 30 Hz cap; the busiest (flips 2700-3300) run 27 to 29.
- **The snow stage, rd12** (Round 1 stage 2, the heavier case, the user
  2026-12-03). Reached with blinx's stage select mod (`RECOMP_STAGE_SELECT=on`,
  `RECOMP_STAGE_SELECT_KEY=F7`, opened by the input script's `key F7` at
  the main menu, one RIGHT to index 1, "rd1 pelura2", then START, and A
  every second in the stage; `runs/gles-backend/p4-rd12-*`):

  | | P4 before 61fcbbc9 | P4 tip |
  |---|---|---|
  | flips/s (untraced) | 5.3 | 15.6 |
  | ms a flip | 188 | 64 |
  | p95 | 221 | 77 |
  | texture stages (traced) | 123 ms a flip, ~129 uploads | 2.3 ms, none |

  About 19k batches (239k methods), 2290 draws and 12750 GL calls a flip;
  GPU 29.5 ms. The texture cache was the whole loss: P3 halved it to 128
  entries on Android, and the stage keeps 401 textures, more than 128 of
  them each flip, so it missed about 129 a flip, each a decode and an
  upload. Metal's 256 (61fcbbc9) keeps them all; 512 buys nothing more.
  What is left (traced, 70 ms): on_draw 34 (glDrawElements 12.3, the vertex
  fetch 10.0, bind 4.5, pixel shader key 3.5), decode 25, the settle wait
  7.5. The P3 build was not measured on rd12 (the route came late in P4).
  Over 11 minutes in the stage (`p4-rd12-thermal`) it holds 15.2 to 15.8
  flips/s, 15.5 in the first minute and 15.2 to 15.7 at ten (a drop of 2%
  at most; the battery 30.7 to 32.2 C). The targets are far: half of 30
  flips/s, p95 about twice 40 ms.
- **P5 (6.1) is not due:** its condition was readback over about 3 ms a
  frame, and the readback is now under 1 ms.
- **Gates:** Mac ctests 0 FAIL; the Mac and Linux builds pass. Phone
  smoke: `nv2a_backend_smoke` passes, `_noalias` passes, `gles_probe`,
  `pb_backend` and `recomp_env_list` pass. `nv2a_backend_smoke_lose`,
  `input_touch` (configure), `launch_env` (mkdtemp) and
  `memory_layout_posix` (ashmem early window) fail the same way at the P3
  tip 6688f43e: not P4 (tasks 5.8). No shared code changed behaviour, so
  the Metal goldens were not rerun.

## P4 continued (2026-12-04)

Toolkit `gles/backend` 4b2c033a -> 13cf962c, three commits, each measured
untraced on the phone (demo windows #2100-#3900, rd12 #1200-#2400;
`runs/gles-backend/p4b-*`):

| | P4 tip | 1c530243 planner | ff8c04f1 SDL | 13cf962c placement | target |
|---|---|---|---|---|---|
| demo flips/s | 27.9 | 27.9 | 29.1 | 30.0 | 30 (met) |
| demo p95 ms | 36.8-51.8 | 36.8-51.8 | 33.8-44.7 | 33.9-34.7 | under 40 (met) |
| rd12 flips/s | 15.2 | 15.3 | 16.7 | 22.6 | 30 (no) |
| rd12 ms a flip | 65.7 | 65.6 | 60.0 | 44.2 | - |
| rd12 p95 ms | 77-81 | 78-79 | 67-69 | 48-50 | under 40 (no) |

(The P4 tip's 28.7 demo in "P4 results" was another day's run; 27.9 is the
same-day A/B.)

- **Stream planner (5.4, 1c530243).** `nv2a_vstream_plan`/`_fill` in
  `nv2a_backend_common`: per attribute a native format (f32, u8n,
  rgba8n, bgra8n swizzled on the CPU, s16n, s16, constant) or float4 for
  CMP and inline payloads, and either one memcpy of the guest's block
  (the common case: every draw in both scenes) or packed per vertex. It
  matches `nv2a_vtx_decode` (ctest `vstream_plan`). Traced it cuts the
  streams stage by a fifth to a quarter; untraced it buys nothing,
  because the ring write was 0.34 ms. Kept for D3D11's adoption.
- **SDL poll sentinel (ff8c04f1).** simpleperf: SDLThread took 20% of the
  cycles. SDL 3.4's `SDL_WaitEventTimeoutNS` pushes a poll sentinel that
  wakes Android's lifecycle pump, so the window loop never blocked. Off on
  Android only.
- **Thread placement (13cf962c, `RECOMP_DEBUG=thread_place`).** With the
  window loop quiet the scheduler still gave the A76s to BLiNX 1's guest
  workers (one a counting spin loop at +2) and ran the walker on the A55s.
  Workers on the six A55s: demo at the cap, rd12 +35%. Forcing the walker
  or guest-main onto the A76s did worse (27.3, 27.0 demo). Default
  `guest-worker:little` on Android only, by sysfs `cpu_capacity`.
- **Dropped:** one fence and one barrier per report rather than per test
  (rd12 22.7 vs 22.6: the 5 ms "close" was the per-mark clock, not GL).
- **Not taken:** `occ_settle_us=0` on rd12 is 26.0 flips/s (demo 30.0
  either way), but every late test then reads its address's last count;
  a correctness trade for the user.
- **rd12 now** (traced, 50.7 ms; GPU 29.6): on_draw 21.8 (draw 8.2 for
  2266 draws, streams 5.3, bind 3.0, pixel shader key 2.3), decode 18.8,
  settle wait 8.1. simpleperf over 20 s: guest-main 40%, guest workers
  29% (on the A55s), nv2a-ack 22%; the walker's top symbols
  `nv2a_pb_exec_method` 7.6%, `nv2a_vstream_fill` 6.8%, `nv2a_pb_scan`
  5.7%, memcpy 5.1%, `gles_on_draw` 4.3%. guest-main spends 8.7% in the
  TLS descriptor resolver (`tlsdesc_resolver_dynamic`) and about 15% in
  the DSP: a lead for the Android build, not the backend.
- **Gates (13cf962c):** deterministic @attract vs Metal flips 2300/2600 mae
  0.02, 0% bad, census 29466/26916 unchanged; phone ctests 0 failed; Mac
  ctests 209 pass, 0 FAIL; BLiNX 1 macOS and Linux builds link. BLiNX 1
  Metal deterministic @attract, the 4b2c033a build against 13cf962c
  (`p4b-base-metal`, `p4b-tip-metal`): flips 2300 and 2600 byte-identical,
  census equal. Both differ from P3's `p3a-metal` (mae 5.1 and 3.6) where
  the phone's gles still matches it (0.02): a Metal or Mac-run change from
  before this work, not traced here (follow-up). D3D11 and
  Metal call none of the new code (the planner is gles-only, the placement
  `__linux__`, the SDL change Android): the BLiNX 2 Metal goldens and
  D3D11 are owed to the round sweep.

## P4, rd12 (2026-12-04)

Toolkit `gles/backend` 13cf962c -> eee8f9ca, two commits, each measured
untraced on the phone against the same-day base (demo #2100-#3900, rd12
#1200-#2400; `runs/gles-backend/p4c-*`). First, the lifecycle check:
five HOME/relaunch cycles and a rotation on the demo, each resume logged
`[gles] resume: context current again` and frames carried on
(`p4c-life`).

| | 13cf962c | f43dc3ca deferral | eee8f9ca bind | target |
|---|---|---|---|---|
| demo flips/s | 30.0 | 30.0 | 30.0 | 30 (met) |
| demo p95 ms | 33.8-34.7 | 33.8-34.2 | 33.9-34.2 | under 40 (met) |
| rd12 flips/s | 22.5 | 24.3 | 24.9, 25.0 | 30 (no) |
| rd12 ms a flip | 44.5 | 41.1 | 40.2, 40.0 | - |
| rd12 p95 ms | 48.7-50.5 | 44.0-46.4 | 43.5-44.8 | under 40 (no) |

- **Merge deferral (f43dc3ca, shared walker).** `pb_merge_why` on rd12:
  the chains ended mostly on `SET_DEPTH_MASK`, `SET_BLEND_EQUATION` and
  `BREAK_VERTEX_BUFFER_CACHE` (0x1710) written between batches, nearly
  always back to the value in force. In wide mode (the default) the walker
  now holds up to eight such writes while a chain is open; at the next
  BEGIN of the chain's primitive, if every held register's last write
  equals the current state, the writes are applied and the batch joins;
  otherwise the chain is drawn first and the writes replayed in order, so
  no draw ever sees a state it would not have seen. rd12 draws a flip 2120
  -> 1258; Metal's @attract flip 2300 835 -> 647. What still ends chains
  on rd12 is real: texture changes (0x1B00, about 740 a flip) and alpha
  test and transform constants (0x0300, about 380).
- **Bind libmain's own calls (eee8f9ca, Android link only).** The game is
  a dlopen()ed library there, so every call between its own functions
  went through a PLT stub: 7889 jump slots, 4566 of them `sub_` to `sub_`.
  `-Wl,-Bsymbolic-functions` leaves 403 (libc and driver imports).
- **Dropped, no gain (patches kept in the session, not committed):**
  - TLS local-dynamic for the guest registers (`-mllvm
    -aarch64-elf-ldtls-generation=1`): lld has no `TLSLD_ADD_DTPREL`
    relocations, so it does not link; initial-exec is refused for a
    dlopen()ed library on bionic. guest-main is not the bottleneck
    anyway: it spends its time polling PFIFO and PGRAPH idle
    (`sub_00139240`, `sub_00136D20`) waiting on the walker.
  - Chunked, cached vertex swizzle in `nv2a_vstream_fill`: 24.5, 24.3.
  - No `glFlush` per occlusion report: traced 21.3 vs 21.5, GPU 25.4 vs
    25.5.
  - The walker pinned to an A76 (`nv2a-ack:big`): 24.7, noise.
- **rd12 now** (traced after the deferral, `p4c-defer-rd12-tr`): draw
  18.95 (glDrawElements 6.92), decode 17.1, settle wait 8.06; GPU 25.5.
  simpleperf: the walker is about 87% busy (libmain 55%, the Mali driver
  30%, libc 11%); top symbols `nv2a_pb_exec_method` 9%,
  `nv2a_vstream_fill` 8%, `nv2a_pb_scan` 6%, memcpy 5.5%. GL calls a
  flip: draw 1401, VAO 2195, UBO 1924, query 1738, texture 1089. The next
  levers are per-draw GL state (VAO and UBO binds) and the walker's
  decode.
- **`occ_settle_us=0`, not taken (the user's call):** on eee8f9ca rd12
  is 29.4 flips/s, 34.1 ms a flip, p95 37.8-38.8 (the p95 target met,
  flips/s just short); demo 30.0, p95 33.7-34.4 (`p4c-bsym-*-settle0`).
  The trade is unchanged: every late test then reads its address's last
  count.
- **Metal versus `p3a-metal` (time-boxed, no fix).** Not a toolkit change.
  BLiNX 1 built today against the P3 toolkit 3f07299e gives frames
  byte-identical to the 13cf962c build (and to `p4b-tip-metal`); so does
  the `wt/gles/build-mac` exe with GLES built in, and a run on a clone of
  the default HDD that `p3a-metal` used. The guest diverges from
  `p3a-metal` at flip 1651, the demo's first: from there the per-flip
  method counts run about one flip apart (1005 of 1800 flips equal at a
  shift of one, 48 at none), and the occlusion totals differ
  (`p3a-metal` 27805 tests, 2301 visible, 8 stale settles; every Mac run
  today 29466, 2550, 0). The phone's gles stream matches `p3a-metal`'s
  flip for flip. So no committed toolkit change moved BLiNX 1's Metal
  output: `p3a-metal` came from a run whose guest timing at the demo's
  start fell one flip differently (its stale settles under
  `occ_settle_us=1000000` point at the occlusion path's timing then), and
  today's Metal runs reproduce among themselves. Re-baseline the Metal
  reference from a current build rather than chase a regression. Why the
  Mac lands one flip off where the phone does not is open.
- **Gates (eee8f9ca):** deterministic @attract on the phone vs
  `p3a-metal` flips 2300/2600 mae 0.02, 0% bad, census 29466/26916
  (`p4c-tip-det`); phone ctests 0 failed; Mac ctests 209 pass, 0 FAIL;
  BLiNX 1 macOS and Linux builds link. BLiNX 1 Metal deterministic
  @attract with the deferral (`p4c-defer-metal`) byte-identical to
  `p4b-tip-metal` at flips 2300 and 2600, census equal. The deferral
  changes Metal's and D3D11's merged draws, so the BLiNX 2 Metal goldens
  ran on main cat's generated code against this toolkit: attract, stage1
  and story pass. D3D11 (Proton, native Windows) is owed to the round
  sweep; the bind is Android's link only.

## P4, rd12 continued (2026-12-04)

One measured change at a time on top of eee8f9ca, each an APK on the
phone, rd12 untraced (windows #1200-2400) and the demo (#2100-3900).
The phone throttles once it has run rd12 for an hour: from then rd12
runs fall from about 25.5 to 22-23 flips/s after flip 1500 whatever
the build (the CPU read 61 C; the phone had a box lying on it then,
the user found later, so this is not the phone's own thermal limit:
see "P4, the walker and the Android settle" for the uncovered rerun),
so the verdicts below come from runs
taken cool (the thermal service's CPU under 45 C before each run) or
from interleaved pairs; warm single runs are kept in `runs/` but not
cited. A trace-only count rides along (0a8b3809: the stream line says
how many copies decode inputs after the copied vertex).

| change | rd12 flips/s, ms, p95 | demo | verdict |
|---|---|---|---|
| base eee8f9ca | 24.8, 40.3, 44.0-46.0 | 30.0, p95 33.9-34.0 | - |
| UBO memo (transform, W-depth blocks) | 25.3, 39.5, 42.7-43.4; UBO binds 1919 -> 529 a flip | 30.0 | kept |
| lazy GL occlusion query (only when the SSBO counter cannot answer) | 25.0; query calls 1758 -> 1651 (most are fence polls) | 30.0 | dropped |
| D3DCOLOR swizzle in the vertex program (`vin_swz`) | 25.5 and 25.6, 39.2 and 39.1, p95 41.8-44.1 | 30.0 | kept |
| ES 3.1 separate attribute format (no VAO rebuilds) | 25.5; VAO calls 2201 -> 883 | 30.0 | dropped (no gain) |
| skip texture binds of unused stages | 25.6; texture calls 1089 -> 1087 (rd12 does not toggle stages) | 30.0 | dropped |
| run buffer for decoded-after inputs | 25.7 single, within noise | 30.0 | dropped |
| CMP normal table (no float divides) | 25.0, 24.9, 24.8 interleaved against swz's 25.6, 25.4 | 30.0 | dropped (slower) |
| eight-key combiner memo | cool: 25.7, 25.7, 25.6 against 25.6, 25.3, 25.3, 25.4 without it | 30.0 | kept |

The tip (toolkit 46f91812..4d8818af) against the base, cool and
interleaved: base 25.0, 25.0, 24.9 flips/s (40.1-40.2 ms, p95
43.2-45.4); tip 25.7, 25.7, 25.6 (38.9-39.1 ms, p95 42.2-44.2). Demo
30.0 both, p95 33.8-34.2 (`p4d-fbase-rd12-{c,d,e}`,
`p4d-tip-rd12-{c,d,e}`, `p4d-fbase-demo`, `p4d-tip-demo`). Neither
target is met at the stock settle: rd12 is 2 ms a flip short of 30 and
its p95 2-4 ms over 40. With `occ_settle_us=0` on top, cool: 29.9
flips/s, 33.4 ms, p95 35.3-36.8, both met (`p4d-tip-rd12-settle0-c`);
the demo stays 30.0 (`p4d-tip-demo-settle0`).

- Why the swizzle pays and the attribute format does not: the swizzle
  removes a scattered CPU pass over the ring (the walker is the
  bottleneck); the VAO calls it saves are cheap on Mali's driver, which
  validates attribute state at the draw either way.
- The CMP table lost although the profile put 4% of samples on the
  divide stall in `vs_x4`. Not profiled further; likely the 12 KB of
  table competing with the walker's working set in the A55's L1, the
  loads replacing divides the core partly overlapped. Its test case
  (vstream_plan "cmp every value") went with it.
- Left a flip at the tip (traced swz): streams 4.3 ms (974 of about 1400
  draws decode CMP normals after the copy), draw 7.3, settle wait 8.0,
  GPU 25.5. The settle wait is the stock setting's; without it the stage
  holds 30. What remains at the stock settle is the walker's decode and
  the draw calls themselves; no lever left on the GL side moved more than
  noise.
- **Gates (4d8818af; its tree was tested as 31245c47):** deterministic
  @attract on the phone matches a Metal reference at mae 0.02, 0% bad, census 29466/26916, at flips 2300
  and 2600 (`p4d-tip-det`, `p4d-tip-det2`). The phone's run lands on one
  of the two guest timelines described above, run to run, for the base
  too: `p4d-base-det` matches today's Metal (`p4d-tip-metal`), the tip
  runs match `p3a-metal`; each is 5.1 mae from the other reference.
  The tip without the combiner memo (`p4d-final-det`) also matches. Phone
  ctests 0 failed; Mac ctests 209 pass, 0 FAIL; BLiNX 1 macOS and Linux
  builds link. BLiNX 1 Metal deterministic @attract byte-identical to
  `p4c-defer-metal` at 2300 and 2600, census equal (`p4d-tip-metal`).
  A rerun on the tip without the memo is byte-identical too. No change
  touches the walker's output or merging (all four are in the gles
  backend and the GLSL generator behind a gles-only flag), so the BLiNX
  2 Metal goldens were not rerun. D3D11 is not touched.

## P4, the walker and the Android settle (2026-12-04)

Toolkit `gles/backend` 4d8818af -> ca3eaf25; runs in `runs/gles-backend/p4e-*`.

- **The Android settle default (ca3eaf25; the user, 2026-12-04).** On
  Android the occlusion settle starts from no wait
  (`NV2A_OCC_SETTLE_US_HOST` 0; desktop hosts keep 8 ms);
  `RECOMP_DEBUG=occ_settle_us=N` still overrides it, and the deterministic
  and golden runs pass their full settle explicitly. The trade: a
  visibility test still on the GPU at a settle reads its address's last
  count, so a flare can react about a frame late. The backend smoke's
  occlusion scenes, which compare exact counts, ask for the full wait
  themselves; `occ_reports` checks the host default and runs on the phone
  too (`android_device.sh`). With the default, cool, untraced:

  | | stock settle (P4 rd12 continued) | Android default (`p4e-s0-*`) | target |
  |---|---|---|---|
  | rd12 flips/s | 25.7 | 29.9 (29.9-30.0 a window) | 30 (met: the game's 30 Hz cap) |
  | rd12 ms a flip | 38.9-39.1 | 33.4 | - |
  | rd12 p95 ms | 42.2-44.2 | 36.2-37.6 | under 40 (met) |
  | demo flips/s, p95 | 30.0, 33.9-34.2 | 30.0, 33.8-34.1 | 30, under 40 (met) |

  Deterministic `@attract` with `occ_settle_us=1000000` (`p4e-s0-det`):
  flips 2300 and 2600 at mae 0.02, 0% bad, census 29466/26916. Lifecycle,
  three HOME/relaunch cycles on the demo (`p4e-s0-life`): three resumes,
  frames carry on at 30 flips/s. Since rd12 now sits at the cap, the walker
  changes below are measured at the stock settle (`occ_settle_us=8000`
  explicit), where the stage is not capped and a gain shows.
- **The settle budget on rd12 (orchestrator's data point, `p4e-occ*-{a,b}`).**
  Interleaved 0, 1000, 2000, 8000 us, two rounds, each from under 45 C,
  all with `RECOMP_TRACE=flip` (for the occlusion totals; it costs about
  0.7 flips/s on each arm, so read across the row, not against the
  untraced figures above). Per flip over presents 1200 to 2400; rd12
  issues 42 visibility reports a flip. "Settled stale" is a test still on
  the GPU at the settle, given its address's last count; "amended" is
  one whose true count, when it came, differed from that and was
  written over the slot (the title may have read the stale one first).
  No test went past the late limit (0 late) in any arm.

  | `occ_settle_us` | flips/s (a, b) | ms a flip | p95 ms | settled stale / 42 | amended | settle wait ms |
  |---|---|---|---|---|---|---|
  | 0 (Android default) | 29.2, 29.3 | 34.3, 34.2 | 38.6-42.7 | 31.6, 31.7 | 1.74, 1.76 | 0 |
  | 1000 | 28.0, 28.8 | 35.7, 34.8 | 39.7-42.2 | 26.8, 27.5 | 1.67, 1.70 | 1.09 |
  | 2000 | 28.1, 27.9 | 35.6, 35.8 | 40.0-42.9 | 24.7, 23.9 | 1.64, 1.60 | 2.09 |
  | 8000 (desktop) | 24.3, 25.0 | 41.1, 40.0 | 44.0-57.3 | 5.1, 4.9 | 0.59, 0.61 | 6.9-7.0 |

  A short budget buys little: 1 or 2 ms still settles 57 to 65% of the
  tests stale (75% at 0), and the reads whose count actually changed
  drop only from 1.75 to 1.6 a flip, for 1 to 1.4 flips/s. Only the full
  8 ms brings the stale ones down to 5 a flip (0.6 changed) and costs
  4.5 flips/s and 6 ms a flip; even 8 ms is not exact on rd12. Counts
  ready sooner (an earlier flush or fence) were not worked on this round
  (scope 2 dropped to "only if cheap" with the Android default); the
  earlier tries, one fence per report and no flush per report, are in
  tasks 5.9's dropped list. So exact counts on rd12 cost today what the
  8000 row shows, or more for the last 5 a flip.
- **Where the walker's time goes now** (simpleperf over 25 s of rd12,
  call graphs by frame pointer, `p4e-prof0`). The nv2a-ack thread: libmain
  54%, the Mali driver 30%, libc 11%. By path: the draws (`draw_primitive`
  and under) 32% (`nv2a_vstream_fill` 6.9, the ring memcpy 3.3, `fs_select`
  1.6, `nv2a_stage_hash` 1.4), the driver 25% (no frame pointers below
  it), `nv2a_pb_exec_method` itself 9.6, `nv2a_pb_scan` itself 6.2, the
  merge (`nv2a_merge_add` 2.7, `merge_take` 1.7, `nv2a_prim_to_list` 0.9),
  the render-target ownership hash at the depth clear (`rt_own_hash`) 2.3,
  `vsh_method` 1.8, `nv2a_pb_exec_run` 1.7. One rd12 flip
  (`RECOMP_DEBUG=pb_mlog`, `p4e-mlog`): 233.5k methods, of which 98k
  transform program and 37k transform constant words (taken as runs by
  `nv2a_pb_exec_run`, one call a header), 37k `SET_BEGIN_END` and 18.7k
  `DRAW_ARRAYS` (18.6k batches of 3 to 12 vertices, each `BEGIN`,
  `DRAW_ARRAYS`, `END`), 6.5k each cull enable and cull face. So about 97k
  methods a flip go word by word through `nv2a_pb_exec_method`, whose
  prologue saves twelve registers and checks a stack canary (the
  `FLIP_STALL` case's address-taken locals), and whose switch compiles to a
  compare tree: the cost is spread over every method, with no hot case
  to take out. A quarter of `nv2a_pb_scan`'s own samples sit on the load of
  the pushbuffer word.
- **The changes:**

  | change (rd12, `occ_settle_us=8000`, interleaved, cool) | base | with it | verdict |
  |---|---|---|---|
  | prefetch the pushbuffer 512 bytes ahead in `nv2a_pb_scan` (`p4e-pf-rd12st-{a,b}` vs `p4e-base-rd12st-{a,b}`) | 25.7, 25.7 flips/s; 39.0, 39.0 ms; p95 42.3-43.4 | 25.7, 25.8; 38.9, 38.7 ms; p95 41.8-43.4 | dropped: inside the run-to-run spread |
  | the merge writes its 16-bit triangles straight into the list, not through `nv2a_prim_to_list`'s 32-bit scratch (`p4e-mrg-rd12st-a` vs `p4e-base2-rd12st-a`) | 25.7 flips/s, 38.9 ms, p95 42.6-43.3 | 25.5, 39.1 ms, p95 42.1-50.8 | dropped: no gain |

  Both kept the walker's output: on Metal, deterministic `@attract` was
  byte-identical to `p4d-tip-metal` at flips 2300 and 2600 with each
  (`p4e-pf-metal`, `p4e-mrg-metal`, census 29466/26916, the same draws a
  flip), and the merge change passed the BLiNX 2 Metal goldens
  (`p4e-mrg-b2golden`, all eight checkpoints CLOSE), the Mac ctests (209, 0 FAIL) and a new
  `pb_draw_merge` case checking its list against `nv2a_prim_to_list` for
  every joinable primitive, n 3 to the batch limit, flipped and not.
  Neither moved rd12: the walker's decode is spread thin over ~97k
  methods a flip, and at the Android default the stage already sits at
  the 30 Hz cap, so further decode work buys headroom only. The patches
  are kept in the session notes, not on the branch.
- **The two `@attract` timelines (time-boxed, no fix).** Not the phone's:
  the Mac's Metal runs land on either too, run to run (`p4e-base-metal`
  matches `p3a-metal` at mae 0.00, `p4e-pf-metal` and `p4e-mrg-metal`
  `p4d-tip-metal` byte for byte, all with census 29466/26916). The two
  part at flip 147, not at the demo: the script's `tap START until open
  h_title02a.sfd` presses START at the first pad poll after the intro
  movie opens, and the title starts the title screen at flip 147 (11303
  methods) on one timeline and at 148 on the other (a 1955-method movie
  frame first). The pad layer (the game's `src/pad_input.c`) moves to a
  new poll when `usb_gamepad_flips()` changes, and that count is the
  walker's flip, stored by the nv2a-ack thread (usb_gamepad.c: "a stale
  read is a flip late"); the OHCI thread that asks for the pad state runs
  on the deterministic mode's vblank grant. Whether the walker has
  executed flip N's `FLIP_STALL` when the vblank's OHCI pass reads the pad
  is host-thread timing, so the START edge reaches the title one frame
  early or late. The phone logs show the press after flip 145 on one
  timeline and after 146 on the other (`p4d-tip-det2`). A fix would move
  the script's poll clock off the walker's flip count onto the guest's
  own frames in the deterministic mode (the vblank count, or the title's
  pad reads); that is a pad-layer change in each game, not small, so it
  is left as a follow-up. Until then, compare a deterministic run with
  both references, or start the script after the intro (`wait open
  h_title02a.sfd` first).
- **Thermal (uncovered, the Android default; follow-up open).** The
  61 C throttle after an hour of rd12 (P4, rd12 continued) was taken with
  a box lying on the phone, so it is not the phone's own limit; it now
  lies uncovered on a metal sheet. P4's 11-minute rd12 run
  (`p4-rd12-thermal`) and the 11-minute demo run (`p4-thermal`) showed no
  drop. The uncovered 30-minute tries are not a sustained rd12 result:
  `p4e-thermal30` is one rd12 pass, then a game over at about 615 s (the
  script only taps A and the stage timer runs out) and 20 minutes of the
  title loop at 60 flips/s (51 draws a flip); `p4e-thermal30x3` re-entered
  the stage but the stage-select cursor carried on to rd13 and rd14. In
  `p4e-thermal30rd12` the route entered rd12 three times (rd12.mit loaded
  three times; 1396 draws, about 8.85k GL calls a flip at presents 3000,
  30000 and 50100), with two title and stage-select passes of about 25 s
  between. In the stage every 300-flip window read 29.4 to 30.0 flips/s,
  p95 35.6 to 39.8 ms, and the CPU stayed at 53 to 57.7 C; its tail after
  the third game over is the title loop again. The round was stopped
  there; a sustained-load check that keeps one stage alive (or a looping
  `@attract`) stays open as a follow-up.
- **Gates (ca3eaf25):** Mac ctests 209, 0 FAIL (`occ_reports` with its
  host-default case); `android_device.sh` on the phone 0 failed
  (`occ_reports` added to its list); the Mac BLiNX 1 build links and the
  Linux cross-build compiles; the phone's deterministic `@attract` and
  lifecycle as above. Owed: the D3D11 round sweep (the default is
  Android-only, so D3D11 and Metal are unchanged by construction).

## P6: scale and aspect (7.1, 2026-12-04)

Moved ahead of P5 so the Android pre-launch screen can offer render scale
and widescreen (the user, 2026-12-04; widescreen first, since 1x is good
enough on the phone). Toolkit a3852694 on `gles/backend`.

- **What the user saw before.** The menu saved both keys (the play logs
  show `menu: saved 1 key` and the next launch loading them), but
  `opts_drop` reset `render.scale` to 1 at every flip, so the menu reread
  1 on reopening and the picture stayed 640x480 4:3: "ignored on gles",
  not a save bug.
- **Shape: Metal's, through the shared rules.** Targets and depth buffers
  live at host size (`nv2a_host_pad` for the Hor+ columns,
  `nv2a_host_size` for the factor, lowered to fit `GL_MAX_TEXTURE_SIZE`).
  Seeds upscale the guest bytes; write-backs read the host pixels and
  box-filter the guest columns down. D5's upside-down targets keep the
  shared top-left host boxes valid for `glScissor` and `glReadPixels`
  unchanged. The draw path follows `metal_on_draw` step for step: the 2D
  scan, squeeze, screen quads and bands, fill quads, flat and placed
  batches, the HUD lift, `nv2a_aspect_map` and `nv2a_vp_tie_fill`, and
  `nv2a_merge_placed` for the walker. Window and self copies, 2D blits
  and their twins carry pad, factor and squeeze; the present shows the
  host-size frame, so the SDL presenter letterboxes the wide shape.
- **The one GLES-specific piece: lazy vertex decode.** The stream planner
  (5.4) puts the guest's own vertex formats in the ring, so nothing holds
  float4 positions for the Hor+ rules. `vf_decode` builds them only when
  a rule asks (`nv2a_aspect_due`, a quad or fill test), as D3D11 does:
  stock never decodes.
- **Live behaviour.** `render.scale` is FLUSH: a change at the flip syncs
  and drops the targets and depth buffers and rescales the occlusion
  counts (`opts_at=900:scale=2,1800:scale=1` on the Deck: 1280x960 from
  flip 900, 640x480 again from 1800, frames 2300 and 2600 byte-identical
  to the stock run). `display.aspect` stays RESTART, as on Metal and
  D3D11. A context loss reseeds at the current host size (`gles_lose=1500`
  at 2x 16:9: frames after it match Metal 2x 16:9 at mae 0.22 or less).
  `render.snap_2d` uses the basic shaders' snap variants; `render.aniso`
  uses `EXT_texture_filter_anisotropic` (the phone has it), dropped with
  one line without it. `textures.detile` stays dropped (no pack on gles).
- **Frames.** Deterministic `@attract` with `occ_settle_us=1000000`,
  host-size dumps from the new `gles_host_dump` against `metal_host_dump`.
  Every run is compared with a run on its own timeline (P4, "the two
  `@attract` timelines"): 3 of the Deck's first 4 enhancement runs landed
  on the second one, and were rerun or paired with a Metal run there.

  | run | against | host frames 1200-2700 | guest frames 2300, 2600 |
  |---|---|---|---|
  | phone stock (`p6-phone-det`) | `p4e-base-metal` | - | mae 0.015, 0.018, no bad pixels; census 29466/26916 |
  | Deck stock (`p6-deck-stock`) | `p4e-base-metal` | - | mae 0.28, 0.06 (P3's radeonsi figures) |
  | Deck 2x (`p6-deck-s2`) | `p6-metal-s2` | mae 0.04-0.29, max 68 at an edge, no bad | mae 0.30, 0.06 |
  | Deck 16:9 (`p6-deck-w169`) | `p6-metal-w169` | mae 0.02-0.18, max 28, no bad | mae 0.17, 0.06 |
  | Deck 2x 16:9 with a context loss (`p6-deck-w169s2-lose`) | `p6-metal-w169s2` | mae 0.02-0.22, max 87, no bad | mae 0.18, 0.06 |

  The smoke test now runs its render.scale and Hor+ cases on gles too
  (write-back box filter, whole and partial blits with pads, the twin's
  write-back): all pass on radeonsi and llvmpipe, plain and with
  `gles_caps=mali` and `floor`.
- **Phone costs** (untraced, Android default `occ_settle_us=0`, one run
  each; demo = `@attract` windows 3000-3900, rd12 = the stage from
  present 3300; runs `runs/gles-backend/p6-<config>-{demo,rd12}`).

  | config | title flips/s, p95 | demo flips/s (min), p95 | rd12 flips/s (min), p95 | rd12 vs 1x 4:3 |
  |---|---|---|---|---|
  | 1x 4:3 (stock) | 60.0, 22-24 | 30.0 (30.0), 33.8-34.2 | 29.9 (29.0), 36.3-38.6 (one window 44) | - |
  | 1x 16:9 Hor+ | 60.1, 22-24 | 30.0 (29.9), 33.9-34.2 | 25.8 (25.4), 43.2-45.1 | -14% |
  | 2x 4:3 | 59.9, 22-23 | 30.0 (29.4), 33.9-39.8 | 25.4 (24.8), 41.1-48.7 | -15% |
  | 2x 16:9 Hor+ | 60.0, 19-20 | 29.5 (24.0), 35.2-51.8 | 19.5 (19.3), 53.3-59.3 | -35% |
  | the user's config: 2x 16:10, aniso 16, linear, snap_2d | 60.0, 18-21 | 29.8 (25.9), 34.2-47.2 | 21.2 (20.0), 49.1-67.0 | -29% |

  Stock is unchanged against P4 (demo 30.0, p95 ~34; rd12 29.9, p95
  36-38). The demo holds the 30 Hz cap at 1x 16:9 and 2x 4:3; it drops in
  its heavy windows only at 2x 16:9. On rd12 each of 16:9 and 2x costs
  about 15%, and together about a third. For the pre-launch screen's
  low-tier default: 16:9 at 1x is the one that keeps the demo at the cap
  and rd12 at 26 flips/s; 2x on top is not recommended for this phone.
  First launches of a new config compile the new shader variants (the
  Hor+ and snap keys): load windows of 1-2.4 s max, gone on the next
  launch (program cache).
- **What a plain launch now shows the user.** Their own config.toml holds
  `render.scale=2`, `display.aspect=16:10`, `render.aniso=16`,
  `present.filter=linear` and `render.snap_2d`: from this build they take
  effect. At 2x 16:10 the title runs at 60, the demo at
  29.8 flips/s with heavy windows down to 26 (p95 to 47 ms), and rd12 at
  21 flips/s (p95 49-67 ms): playable but visibly below the cap in
  stages. Setting `render.scale` back to 1 in the menu (live) keeps the
  16:10 picture near the 1x 16:9 cost (rd12 26 flips/s; not measured
  with aniso 16).
- **Why 16:9 costs on rd12 (follow-up, not changed here).** At 1x 16:9 the
  guest draws 6% more a flip (the wide mod's side planes, x1.33), but GL
  draw calls rise 34% (1395 to 1875 a flip, 8840 to 9786 GL calls). Under
  Hor+ the walker only holds batches `nv2a_merge_placed` accepts (the
  settled 3D world), so rd12's depth-off and
  target-sampling batches stop merging. That rule is shared: Metal and
  D3D11 pay it too, with headroom. Widening it is a change to every
  backend and its goldens, so it is left as a follow-up.
- **Gates (a3852694):** Mac ctests 0 FAIL (210 with `reset_statics`,
  which now classes the backend's new statics); the Mac BLiNX 1 build
  links and the Linux cross-build compiles with no new warnings;
  `android_device.sh` on the phone 0 failed (the smoke test's scale and
  Hor+ cases included); the Deck smoke test passes on radeonsi and
  llvmpipe, plain, `mali` and `floor`. Metal and D3D11 code is unchanged
  (only `nv2a_pb_gles.c`, the env row and the smoke test's gles flag), so
  their goldens are not due; the round sweep covers them.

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
    the P0 census shows attract depends on counts. **P0: it does** (the lens
    flare); see P0 results. **Taken (the user, 2026-12-03):** exact counts
    move from P6 into P3, through ES 3.1 SSBOs and `early_fragment_tests`
    behind a caps check (D8), and P3's phone acceptance requires BLiNX 1's
    attract lens flare to match.
11. **Vulkan 1.1 as the mobile path instead.** *Recommendation:* GLES now.
    Reconsider Vulkan only if P4 shows the driver's per-draw overhead capping
    flips/s.
