# Tasks

## 1. Toolkit

- [x] 1.1 `src/d3d/gles_warm.{c,h}`: the queue, the compile thread, take, wait
      and claim, the text check, pause and stop, and the warm list (read,
      append, dedupe, damaged lines, another version's file, the cap)
- [x] 1.2 `gles_host`: the share context (same reset strategy, its own
      pbuffer where surfaceless is missing), bind and release on the thread
- [x] 1.3 `nv2a_pb_gles.c`:
      - shader identities (`v`, `c`, `pass`, `b0`/`b1`, `o`);
      - `compile_sh` deferral for the thread's texts;
      - `program()`: take, then the fence, then the cache or a local link;
      - the thread's build (cache, compile, link, store, fence);
      - `warm_text`, `warm_flip` (open, start, the settings signature,
        queue), `warm_record`, `warm_log`;
      - suspend pause and loss teardown
- [x] 1.4 `nv2a_ps_key_settings()` factored out of `nv2a_ps_key_build`
      (byte-identical keys)
- [x] 1.5 `RECOMP_GLES_WARM` row (Config)
- [x] 1.6 `tests/gles_warm` ctest (fake build callbacks, temp list files),
      plain and under TSan

## 2. cat

- [x] 2.1 `docs/env.md`: the `RECOMP_GLES_WARM` row and the Config count
- [x] 2.2 TASKS: the Metal/D3D11 warm-up follow-up, the
      first-session follow-up (D8)

## 3. Gates

- [x] 3.1 Mac toolkit ctests 0 FAIL (218 pass, 9 skip, 14 n/a at 1ab91f02) (`tests/posix_ctest.sh`), once the disk
      allows (≥ 43 GB before the build). Open: the Mac had 40-41 GB free;
      tests/gles_warm passes standalone (plain and TSan)
- [x] 3.2 BLiNX 1 Linux cross-build links; Android APK builds (on the PC)
- [x] 3.3 GLES on Mesa (Deck, under the run lock): nv2a_backend_smoke
      (gles) 0 FAIL; BLiNX 1 deterministic @attract frames vs Metal as in
      gles-backend (flips 2300, 2600), a run with an empty list and one
      with the list it wrote, which must match each other byte for byte
- [x] 3.4 cat: `uv run pytest scripts`, ruff (docs only, test_env_doc)

## 4. Phone (after the orchestrator's GO)

- [x] 4.1 Before: r1 (cold) and r3 (moving) as in runs/profile-entry, the
      old build (the numbers on file)
- [x] 4.2 After, cold: r1 with an empty list and an empty cache (the
      first session: expected unchanged)
- [x] 4.3 After, second session: r1 again (the list and cache from 4.2)
- [x] 4.4 After, moving: r3 twice. The first run lists the new area's
      programs and the second is warm
- [x] 4.5 After, settings change: r3 at scale 2 and snap_2d with the list
      from 4.4 and the stock-filled cache (the r4 case)
- [x] 4.6 The installed app back to the user's build

## 5. Report

- [x] 5.1 Measurements in design.md, `notes/gles-warmup/merge-note.md`

## 6. Added during the work

- [x] 6.1 `RECOMP_DEBUG=gles_salt` (D9) and its env.md Debug row (count
      164, which also fixes main's stale 162)
- [x] 6.2 `warm_have`: no queueing of pairs the draw path already has (D9)
- [x] 6.3 Review fixes: a suspend waits for the build in hand and its
      fence; the old settings' unused programs freed; the format in the
      header and bad lines dropped; bounded takes; cut last lines; thread
      placement a TASKS follow-up
- [x] 6.4 After the fixes: the Deck smoke and @attract identity rerun (`runs/gles-warmup/deck2`: identical, per timeline)
