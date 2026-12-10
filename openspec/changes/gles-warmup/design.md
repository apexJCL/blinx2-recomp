## Context

- **Base:** toolkit `posix-host/portability` 70e59496, cat `main` 46e528b7.
  The GLES backend is the archived-in-place `openspec/changes/gles-backend`
  (merged as bc443bf4). Its design D7 promised "a prewarm list and
  `KHR_parallel_shader_compile` in P4". P4 dropped the KHR extension
  because the phone does not have it, and never built the list.
- **Where the time goes** (`runs/profile-entry/`, split30 tables, Mali-G57,
  r32p1):
  - a shader compile is about 24 ms and a link up to 130 ms (gles-backend
    p4-prof0);
  - r1 (cold caches): flips 601-630 average 139.5 ms with a 2502 ms flip,
    94.5 ms a flip in `px_shader`;
  - r3 (stage programs cached, moving): 9 new programs over flips 900-1800,
    compiles of 126, 100 and 242 ms in single 300-flip windows (worst flip
    124 ms);
  - r4: user settings (scale 2, snap_2d) on the stock-filled cache gave 0
    hits and 59 misses. Its stage-entry compiles were still cheap, 123 ms,
    because Android's own EGL blob cache, which libEGL keeps for every app,
    already had those texts from the user's earlier sessions. That cache is
    keyed by text as well, so it is cold for any text the app has never
    compiled on the device.
- **The draw path** (`gles_on_draw` → `vs_cache`, `fs_select`,
  `occ_program` → `program()`) runs on the NV2A ack thread. A first-time
  pair compiles both texts (`compile_sh`, deferred when the cache has a
  marker for the text) and links, all inside the draw.

## Decisions

### D1. Compile off the critical path: a thread with a shared context

The candidates:

| | what draws meanwhile | correct | on the phone |
|---|---|---|---|
| `KHR_parallel_shader_compile` | the draw waits on `COMPLETION_STATUS` at use | yes | **no extension** |
| draw with a fallback program (basic shader) | wrong pixels for the frames it takes | **no** | yes |
| skip the draw until ready | a missing object | **no** (and not acceptable as a default) | yes |
| **a compile thread, the draw takes or waits** | the right program, never anything else | yes | yes |

Adopted: the last one. One thread with its own EGL context in the
backend context's share group (`gles_host_share_new`). The context is
made with the same reset strategy as the first context, because
EXT_create_context_robustness requires it within a share group. It is
surfaceless, or on its own 1x1 pbuffer, since a pbuffer can be current on
only one thread.

- The thread makes a program exactly as `program()` does:
  - from the program cache by the same key, else compiled and linked with
    the retrievable hint;
  - then the binary and both texts' markers are stored, through its own
    `shader_cache` handle (its own temporary names);
  - then a fence and a flush.
- Uniform-block and sampler bindings are program state. `program()` sets
  them on the ack thread, after the fence, so the adopted program goes
  through the same tail as a local link.
- Program objects are shared state in GLES. The fence makes the link
  visible to the ack thread's context before the first use
  (`glClientWaitSync`, through `fence_wait`, which gives up on a lost
  context).
- One thread, not one per core. The ack thread, the guest threads and the
  presenter already hold the A76 cores, and the thread is off the critical
  path either way. It runs where the scheduler puts it. On Linux and
  Android it is named `gles-warm`.

### D2. The draw path's rule: take, wait, or link here

`gles_warm_take(vs, fs)` matches on the two texts byte for byte, after a
64-bit hash. It answers in one of four ways:

- **made:** the program and its fence are handed over once;
- **being made:** wait for it. The wait is never longer than compiling and
  linking here would take, since the thread has already started;
- **queued:** taken out of the queue and left to the caller, which links
  it here as before. The thread never makes it after that. Waiting for it
  could mean waiting behind the rest of the queue;
- **failed or unknown:** the caller links it here. A bad text then fails
  where and how it always did: the same log, the same fallback to the
  basic text, the same "remembered as bad".

A text the thread compiled, or loaded a program made from, is deferred by
`compile_sh` as a cache-marked text is: no compile here unless a link here
needs one. With the program cache on, the thread's markers already do
this. The in-memory check (`gles_warm_text_ok`) also covers
`RECOMP_GLES_CACHE=off`.

### D3. The warm list: settings-independent identities

A list of texts would go stale at the first settings change, which is the
problem r4 shows. The list holds what the texts are made from:

| identity | what it is | made into |
|---|---|---|
| `v<hex>` | the vertex program's microcode from `start` up to FINAL (what `d3d8_vsh_parse` reads) | parse plus `d3d8_vsh_generate_glsl` with this driver's clip define |
| `c<hex>` | the alpha-test flag, then the 39-word combiner key with key[36]'s settings bits (render scale class, hor+, snap_2d) cleared | the key with the bits of the settings in force (`nv2a_ps_key_settings`), `nv2a_ps_key_state`, `d3d8_combiners_generate_glsl` |
| `pass` | the fixed-function vertex text | `vs_pass`, with or without the clip define |
| `b0`, `b1` | the basic fragment text, without and with kills | the snap variant when snap_2d is on, else the plain one |
| `o<identity>` | the counting variant (exact occlusion) of that text | `occ_text`, the transform `occ_variant` applies |

- **Recording:** `program()` notes each new program it links or adopts by
  its two shaders' identities. A shader records its identity when it is
  compiled. Programs linked before the list is open, during the first
  flip, are noted when it opens. Only new lines reach the file, as
  appends. A file from another format version is replaced whole at the
  first new line, through a temporary and a rename. Lines that do not
  parse are skipped. The cap is 4096 programs.
- **Where:** `<HDD root>/ShaderCache/gles-warm.txt`, one per title (the HDD
  root is per title). It sits beside the program cache, not inside it, so
  the cache's LRU prune never deletes it and a driver update keeps it.
  `RECOMP_GLES_WARM=<absolute file>` puts it elsewhere; the phone tests
  use that. The identities hold the game's own vertex microcode and
  combiner registers. That is the same kind of data the program cache
  already keeps next to it, private to the device.
- **When it is queued:** at the first flip after the HDD root is known, the
  thread starts and every listed program is made into texts at the
  settings in force and queued, in list order, which is first-use order.
  The stage-entry programs of the last session therefore come first. Each
  flip compares a signature: the settings bits plus the clip define. When
  it changes (render.scale or snap_2d from the menu), the list is queued
  again for the new texts. Text generation for a typical list (about 60
  programs) is a few ms on the ack thread at the first flip.
- **Why not by game state alone:** the identities are the game's state. A
  key that leaves out the settings names the same combiner setup at every
  setting, so one list serves them all.

### D4. A less settings-dependent cache key: not by changing the texts

The settings that change texts:

- render scale above 1: `rect_snap` emits `nv2a_snap_uv`;
- hor+: `rt_offset` emits `tex_scale.w`;
- render.snap_2d: emits the 2D snap.

render.aniso does not touch any text. These are real code changes: the
snap helpers sample differently. Making them uniform-driven would:

- change the stock text, and with it every golden's shaders;
- break the twin rule with the MSL and HLSL emitters, whose key-parity and
  hash tests lock the texts together;
- add a branch per stage to every stock pixel on Mali.

The program cache's key stays the full text. That is correct by
construction: it keys exactly what the driver compiles. The settings
problem is solved one level up, in D3: the list regenerates the texts for
the settings in force, and the thread fills the cache for them.

### D5. Default on, off is the old path

`RECOMP_GLES_WARM` is a Config row next to `RECOMP_GLES_CACHE`. It takes
the same values through `shader_cache_env`; a relative path turns it off,
with a line. It defaults on, as the program cache does:

- it changes no pixel and skips no draw (D1, D2);
- it only moves compiles to another thread and earlier in time;
- the backend it lives in is the Android default.

`off` gives every call exactly as before. `warm_on()` gates:

- the identities;
- the take;
- the deferral;
- the flip hook;
- the log line.

### D6. Suspend and context loss

- **Suspend** (gles-backend D10): when `life_service` releases the context,
  the thread is paused. A program being made finishes, and no new one
  starts. It resumes with the context.
- **Loss:** `loss_rebuild` stops the thread (the queue is dropped, the
  running build ends, the context is released), frees the share context
  and forgets every job, since their names die with the share group. The
  next flip makes a new share context and queues the list again.
- **No share context** (driver refusal), or one that cannot be made
  current: one line, and the list is still kept. Draws then make
  programs as before.

### D6b. Bounds and housekeeping (review)

- **Waits:** a pause and a take wait for the program being made at most
  5 s, the same as the backend's fence waits. Past that the worker counts
  as stuck: it gets no more jobs, the draw links its program here, and the
  context is marked stuck (remade at the next flip, or at resume). A
  suspend also waits on the fence of the worker's last program before
  glFinish and the release.
- **Settings change:** before the new texts are queued, the old ones'
  unused programs are freed (fence, sync, program) and their queued jobs
  dropped. The job table is the list's size.
- **The file:** the header names the format (`v2 k39 i1`: the key size
  and the identity version). A file of another format is replaced. Lines
  that do not parse, duplicates, identities the backend refuses, and a
  last line cut short by a crash are left out of the next rewrite.

### D7. Backends agree

The warm-up is a GLES mechanism under a GLES-only key. It changes no
behaviour any backend shares; the only shared edit is a refactor that
keeps the keys byte-identical. Metal (MSL compiled through
`newLibraryWithSource`) and D3D11 (D3DCompile with the DXBC cache) have
their own first-draw compiles. A warm list for them is the tracker item's (and
The tracker item's) work. It is recorded as a TASKS follow-up rather than mirrored
here.

### D8. The first session

With no list there is nothing to warm, so a first-ever launch on a device
compiles at first draw as before, through Android's EGL blob cache and the
program cache.

Two ways to close it, both follow-ups:

- **A build-time list.** The wizard or CLI could run the game's attract
  and first stages headless at build time and ship a list. The list is
  derived from the user's own disc, so it never reaches a public repo.
- **Speculative pairs.** When a new vertex or fragment text appears, link
  it with the texts it is most often paired with. The list shows how often
  a new program's two texts were both already known (see Measurements).

### D9. Measuring on a device that has compiled the texts

Android's EGL blob cache makes a text the app compiled before cheap again,
so a cold program cannot be measured twice. `RECOMP_DEBUG=gles_salt=<word>`
(Debug tier) adds a `// xbr-salt <word>` line after `#version` to every
text, the thread's too. Each run then has texts new to both caches. Frames
are unchanged.

The list also repeats the programs the draw path linked before it opened,
and a settings change back to an earlier signature repeats every program.
`warm_have` skips pairs the ack thread already has.

## Measurements

### Phone (Moto Edge 20 Lite, Mali-G57)

Toolkit d9892a62 with blinx main 09c17c4. The APK was built on the PC and
re-signed with the Mac debug key. `runs/gles-warmup/phone/`.

Every run:
- used `gles_salt` with a new word and an empty program cache, so every
  text was new to both caches;
- had its own HDD and saves under `files/gles-warmup` (the user's files
  stayed byte-identical);
- started with the CPU below 42 °C.

Routes are runs/profile-entry's r1 (cold, still) and r3 (moving), with
300-flip windows: max flip / compile ms in the window / programs.

| run | warm list | stage entry (flips 601-900) | moving (flips 901-1800), each window |
|---|---|---|---|
| b1 r1, warm off | - | 3036 ms / 3383 ms / 46 new | - |
| a1 r1, list empty | written | 1078 / 739 / 46 new | - |
| a2 r1, second session | a1's | **409 / 6.0 / 0 new** (48 handed over, 0 waited) | - |
| b3 r3, warm off | - | 1041 / 749 / 46 new | 141 / 114, 97 / 108, 144 / 238 (9 new) |
| a3 r3, first moving | a1's (no rd12 moving programs) | 400 / 5.7 | 141 / 115, 96 / 105, 118 / 161 (9 new) |
| a4 r3, second | a3's | 423 / 6.6 | **49 / 0.2, 36 / 0.2, 42 / 0.4** (0 new) |
| b5 r3 at scale 2 + snap_2d, warm off | - | 3102 / 3530 | 153 / 245, 213 / 296 |
| a5 r3 at scale 2 + snap_2d | a3's (written at scale 1) | **433 / 6.7** | **55 / 0.2, 41 / 0.2, 50 / 0.3** |

- **Second session:** the stage-entry compile time falls from 0.74-3.4 s
  to 6 ms. The thread makes the 48 listed programs (about 1 s of work, about
  21 ms each) during the attract. Every draw finds its program made: 0
  waited, 0 linked here. Only the 2 programs of the first flip are linked
  on the ack thread, because the list opens after that flip.
- **Moving:** the 9 rd12 programs listed by a3 cost a4 nothing. The
  windows' worst flips go from 97-144 ms to 36-49 ms, against 33.3 ms a
  flip at 30 flips/s.
- **Settings change (the r4 case):** a list written at scale 1 warms a
  scale 2 + snap_2d session completely. All 57 texts are regenerated at
  the new settings and handed over. Without the list, the stage entry costs
  3.1 s.
- **What is left at stage entry:** a 400-430 ms flip with 6 ms of
  compiles. It is not shader work; it is the stage's own load (textures,
  geometry) and a follow-up.
- **First-ever session:** unchanged, as D8 expected (a1 vs b3). Cold
  compile cost varies a lot between runs (739-3530 ms for the same 46-50
  programs: b1 and b5 vs a1 and b3), which is the driver, not this change.
- **D8's speculative pairs:** of a3's 59 listed programs, 17 had both
  texts already seen in earlier programs, 33 had one and 9 had neither.
  Of the 9 new moving programs, the pairing alone would have missed most.
  A build-time list is the better follow-up.

### Deck (Mesa radeonsi, native Linux build a2046c05c015, under the run lock)

`runs/gles-warmup/deck/`.

- nv2a_backend_smoke (gles): 219 PASS / 0 FAIL on hw, llvmpipe and
  hw + `gles_caps=mali`.
- BLiNX 1 deterministic @attract, flips 2300 and 2600:
  - warm off;
  - an empty list (it writes 76 programs);
  - the second run with that list: 76 made on the thread, 74 handed over,
    0 waited;
  - scale 2 + snap_2d with the scale-1 list: 74 handed over.
- **Frames:** the warm-off, list-cold and list-warm runs are byte-identical
  to each other and to the merged gles reference
  (`runs/gles-backend/merge-deck-gles-attract`). The two scale-2 runs are
  byte-identical to each other. Against Metal (`merge-metal-gles`) the
  difference is mae 0.28/0.05, as at the gles-backend merge.
- The list was stable across runs (no line added by the second run).
