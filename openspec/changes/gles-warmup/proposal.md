# GLES shader warm-up: programs made before the draw path asks

Related: the tracker item
(warm the caches for the enhancement set, Metal and D3D11), the tracker item (D3D11
recompiles at a render.scale change).

## Why

BLiNX 1 on the Moto Edge 20 Lite (Mali-G57) hitches each time a new area
needs a GPU program it has not made yet. The numbers are from
`runs/profile-entry/` (2026-12-04, stock settings except where noted):

- **Moving through rd12 (r3):** each first-time program costs its flip
  75-194 ms of compile and link. The flips show compiles of 126, 100 and
  242 ms in single 300-flip windows (worst flip 124 ms), with 9 programs
  new to both caches.
- **A cold stage entry (r1):** 2.1 s at the first frame. That is 50
  programs and 2.8 s of compiles in all.
- **The program-binary cache** (`RECOMP_GLES_CACHE`, gles-backend P4 5.3)
  only helps a later launch. Its key is the shader texts, and those depend
  on render.scale (scale class) and render.snap_2d. r4 used the cache that
  r1-r3 had filled at stock settings, with the user's settings (scale 2,
  snap_2d): it got 0 hits of 59.

GLES runs every program compile and link on the NV2A ack thread at the
program's first draw, so each one stalls the walker for the whole compile
and link.

## What changes

The toolkit, shared by every game on the GLES backend:

- **A compile thread.** It has a second EGL context in the backend's share
  group: surfaceless, or on its own 1x1 pbuffer. It makes programs from
  their two texts, loading the binary from the program cache or compiling
  and linking, then stores the binary and the text markers as the draw
  path does. It flushes a fence behind each program.
- **The draw path takes, never guesses.** `program()` asks for the program
  of its own two texts:
  - one the thread has made is handed over, after its fence;
  - one being made is waited for;
  - one still queued is taken out of the queue and linked here, as before.
  The program is always the one a link here would make. Nothing is drawn
  with a substitute and no draw is skipped.
- **A per-game warm list.** Each program the game links is noted as two
  settings-independent identities:
  - for vertex programs, the microcode up to FINAL;
  - for the combiners, the key without the render.scale, hor+ and snap
    bits, plus the alpha-test flag;
  - for the fixed texts, "pass", "b0" or "b1", with an "o" prefix for a
    counting variant.

  The list lives at `<save root>/ShaderCache/gles-warm.txt`, beside the
  program cache. It holds no driver identity, so it survives a driver
  update, a cache prune and a settings change. At the first flip the list
  is turned into texts at the settings in force and queued for the thread.
  When the settings' part of the texts changes later (the menu), it is
  queued again. So a second session warms before the stage is entered,
  and so does a session after a settings change.
- **`RECOMP_GLES_WARM`** (Config tier): `on` by default (the list at the
  default path), `0`/`off`/`false`/`no` to turn it off, or an absolute path
  for the list. Off restores exactly the old path: no thread, no list, the
  same calls. It is on by default for the same reason `RECOMP_GLES_CACHE`
  is: it changes no pixel, only when and where compiles run.
- **Logs:** a `[gles] warm-up:` line when the list is opened and when it is
  queued, and a per-present `warm-up` line with the counts (queued, made,
  from the cache, failed, handed to draws, waited for, made here instead).

Not in scope:

- KHR_parallel_shader_compile. The phone lacks it (P0 caps), and the
  thread covers every driver.
- Text changes to make the cache key settings-free (design D4).
- Metal and D3D11. They have their own compile paths and caches; the tracker item
  and the tracker item track their warm-up, and a TASKS follow-up says so.
- The very first session of a game. Nothing is listed yet, so a first
  launch still compiles at first draw. A list produced at build time is a
  follow-up.

## Impact

- Toolkit:
  - `src/d3d/gles_warm.{c,h}` (new; no GL): the queue, the thread and the
    list;
  - `src/d3d/gles_host.{c,h}`: the share context;
  - `src/d3d/nv2a_pb_gles.c`: the identities, `program()`'s take, the
    worker's build, the flip hook, suspend and loss;
  - `src/kernel/nv2a_backend_common.h`: `nv2a_ps_key_settings()`, factored
    out of `nv2a_ps_key_build` (byte-identical keys);
  - `src/platform/recomp_env.h`: the `GLES_WARM` row;
  - `tests/gles_warm` (new ctest).
- cat: `docs/env.md`, with the new row and the tier counts.
- Games: none. No per-game code; BLiNX 1 gets it through the toolkit.
