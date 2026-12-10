## Why

BLiNX 1 runs on Android (blinx `openspec/changes/android-port`),
but only on the CPU rasteriser. On the test phone, a Moto Edge 20 Lite
(Mali-G57 MC3, Dimensity 720, two Cortex-A76 cores), attract runs at about
3.4 fps, about 300 ms a frame. The phone cannot use either GPU backend:
- Metal is Apple-only.
- D3D11 runs off Windows only over dxvk-native, which needs Vulkan 1.3. The
  phone has Vulkan 1.1 (driver r32p1, `runs/android-probe/moto-edge20lite-vkjson.json`)
  and no BC/S3TC/DXT textures.

The phone does have OpenGL ES 3.x with ETC2 and ASTC. The user said
 the GLES backend would follow the CPU groundwork, and on
2026-12-03 asked to step back and plan the new render backend properly.

This change plans an OpenGL ES pushbuffer backend in the toolkit: a third
GPU path beside D3D11 and Metal, behind `RECOMP_PB_BACKEND=gles`, built only
under `XBOXRECOMP_PB_GLES`. The android groundwork already reserves both
(`src/platform/pb_backend.c`, android/groundwork 30a518a7). It also plans how
the backend is tested off the phone, and how it is gated once it exists.

Three candidate designs were judged: a straight port of the Metal backend,
a shared shader IR first, and a mobile-first plan. This change takes the
mobile-first plan as its base and grafts in parts of the other two (design
"Alternatives").

## What Changes

**Toolkit** (branch `gles/backend` in `wt/gles/xboxrecomp`, off
`android/groundwork` until that merges, then rebased onto
`posix-host/portability`; base 3565d5b7):
- **The backend.** `src/d3d/nv2a_pb_gles.c` with the same shape as
  `nv2a_pb_metal.m`:
  - `writes_back=1`, lazy write-back and `sync_guest`, so the headless
    goldens and `nv2a_backend_smoke` work with no new dump code;
  - function names and order mirror Metal's (`surface`, `rt_grow`,
    `tex_bind_body`, `rt_texture`, `gles_flip`, `occ_*`), so a Metal fix maps
    to GLES by name.
- **The host layer.**
  - `src/d3d/gles_host.{h,c}`: its own EGL context (surfaceless, with a
    pbuffer fallback), current only on the NV2A ack thread.
  - A caps struct filled from a GLES 3.0 core floor plus probed extensions.
  - A vendored run-time loader (glad: gles2 3.0 plus the listed extensions,
    and EGL) with vendored Khronos headers. EGL and GLES are `dlopen`ed, so
    nothing links `libGLESv3`/`libEGL` and the backend compiles on every host,
    the Mac included.
- **GLSL ES 3.00 emitters**, twins of the MSL ones:
  - `d3d8_vsh_glsl.c`, `d3d8_combiners_glsl.c`, `d3d8_glsl.h` and
    `nv2a_basic_glsl.h`;
  - a hash-locked `tests/d3d8_glsl_split`;
  - a key-bit parity test across HLSL, MSL and GLSL.
- **One shared hoist.** The 39-word combiner-key builder that Metal and D3D11
  copy-paste moves into `nv2a_backend_common` as `nv2a_ps_key_build`. It is
  the only shared renderer change before the phone runs.
- **Present.** An async double-PBO readback into
  `xbox_FramebufferWindowPresentPixels`. The SDL renderer then keeps the
  overlay, the touch controls, the menu and the Android pause gate with no new
  code (android-port Decision 9). A main-thread GLES presenter comes only if
  the readback measures too slow (design D9).
- **Integration.**
  - A third registration block in `nv2a_pb_exec.c` (`:7682-7693`).
  - "ignored on gles" lines next to the CPU ones (`:7704-7738`) and in
    `enhance_menu.c`.
  - `tests/pb_backend` flips its `gles` assert under the define.
  - `nv2a_backend_smoke` gets a small backend-probe vtable in place of its
    `#ifdef __APPLE__` lookup.
  - A `tests/gles_probe` caps dump.
  - The Android build turns the option on.
- **Lifecycle.** A `host_lifecycle` hook: on suspend, write back dirty
  targets, `glFinish` and release the context; on resume, make it current
  again; on context loss, rebuild everything and reseed it from guest memory.
  A debug knob forces a loss for tests.

**CLI** (`xboxrecomp-cli`):
- `golden_run.py` `BACKENDS` gains `gles`, with a gles tolerance class in
  `golden.json`. References are never re-captured on gles.
- The native-Linux golden recipe runs `RECOMP_PB_BACKEND=gles` on the Deck or
  on the Linux/Proton host under Mesa.

**Games:**
- BLiNX 1 (blinx): the Android package builds with `-DXBOXRECOMP_PB_GLES=ON`.
- After the phone acceptance (P3), the default flips to `gles` on Android with
  the CPU renderer as the fallback, and the manifest moves to
  `glEsVersion 0x00030000`.

**cat:** this spec, the `docs/env.md` rows for the new debug sub-keys, and the
TASKS entries.

Order of work, in agent-days (one is about 8 h of agent time):

| Phase | What | Days |
|---|---|---|
| P0 | Facts: GLES caps on the phone, null-backend run, attract census | 1-2 |
| P1 | Key hoist, GLSL emitters, parity test | 4-5 |
| P2 | Core backend, offscreen, on Mesa | 10-13 |
| P3 | Phone bring-up, exact occlusion counts (ES 3.1 SSBOs), acceptance with the attract lens flare | 3-5 |
| | **First GPU-rendered BLiNX 1 attract on the phone** | **~19-25** |
| P4 | Mali performance, one measured change at a time | 5-10 |
| P5 | Zero-copy present (only if the readback costs over ~3 ms/frame) | 4-12 |
| P6 | Parity and growth (render.scale, hor+, AO, BLiNX 2), deferred refactors | open |

Non-goals:
- Vulkan on the phone (design D2; revisited only on the conditions there);
- run-time ASTC/ETC2 transcoding (build-time packs are the tracker item);
- ANGLE on the Mac (disk);
- `present.shader` (librashader) on GLES;
- enhancements beyond what P6 lists;
- iOS (Metal stays its backend).

## Capabilities

### New Capabilities
- `gpu-backend-gles`: the OpenGL ES 3.0+ pushbuffer backend, its loader and
  host layer, GLSL ES emitters, readback present, Android lifecycle, and its
  gates (Mac compile, Mesa run, phone run).

### Modified Capabilities
- `gpu-backend`: the combiner key builder becomes shared
  (`nv2a_ps_key_build`), with byte-identical HLSL and MSL output. After P3,
  "backends agree" covers three GPU paths (design D12).

## Impact

- **Hosts:**
  - the Mac builds everything and compile-checks the GLSL;
  - the Deck or the Linux/Proton host runs the gles smoke test and the gles goldens under
    Mesa, on Mac-built Linux binaries (the Linux/Proton host may build when it is up on
    Linux);
  - the phone (adb ZY22D6JDLV) runs the probe, the smoke test and the APK.
- **Goldens:**
  - Metal and D3D11 goldens are unchanged. They run only when shared renderer
    code changes (the P1 hoist, `nv2a_backend_common`).
  - Goldens always run at stock. Gles gets its own tolerance and never
    re-captures references.
- **Disk:** the Mac has 46 GB free against the 40 GB floor. No ANGLE build.
  glslang is a small user-space install, and only with the user's OK (Open
  question 4).
- **Tracker:**
  - No GLES item exists yet. `plane-agent search --open gles` and
    `search opengl` find only mentions: the tracker item (groundwork, Ready), the tracker item
    (the Android spike, Backlog: "GLES isn't supported"), the tracker item (mobile
    packs, Backlog) and the tracker item (persistent shader cache, Backlog; the GLES
    program-binary cache is its sibling).
  - The orchestrator files one item per phase under the mobile track parent
    the tracker item, blocked by the tracker item's merge.
- **Upkeep:** a third GPU backend (about 3-4k lines of C plus about 1.2k lines
  of emitters). The parity test, the twin naming and the named P6 refactors
  keep that cost bounded.
