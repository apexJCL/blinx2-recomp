# Design: upstream v0.18.0 sync

Toolkit branch `merge/upstream-v0.18.0`, off `posix-host/portability` e27a20d1. It merges
origin/main 37b61d58 (v0.18.0; the base is f0f8a461, v0.16.0) in merge commit 01bcdfee.
Then it merges `posix-host/portability` 295dbc01 (d6ebc6c7). Each conflict was settled
hunk by hunk, never with -X ours or -X theirs. The per-file log is
`notes/upstream-sync-v0.18/decisions.md`. This document gives the choices that matter.

## Same problem fixed twice

| Problem | Ours | Upstream | Taken | Why |
|---|---|---|---|---|
| Case-folded guest paths | `fix_case` in kernel_path.c (Deck) | `fold_case`, f75bc520 | upstream | Upstream first. It folds on every host, so macOS and Linux give the same name. Our keep length (`fixed`) stays. The warn-once table goes. |
| Handle validation | file registry, c8a8214f | handle table, 1c9630f2 (#241) | upstream | Upstream checks every handle; ours checks only files. Our marked-event multi wait, the abortable wait and release_on_set now use `obj_from_handle`. `w32_open_file_handles` stays as a counter. |
| x86-64 MMIO decoder | `mmio_decode.h` (`MMIO_DECODE_X64`), 0a81224b/e0b4ca74 | `mmio_decode_x86_64.h`, 08e727f6 | ours, now a superset of both | Ours already serves the Win32 VEH and the Linux ucontext, with traces and ALU forms. The merged OHCI hunk sat under `OHCI_TRAP_POSIX`, which our tree never defines. That gave a Bus error in usb_ohci_posix. Upstream's header and its ohci/apu hunks are dropped. The RAM-alias fold in `bus_resolve` stays. The forms only upstream's header decoded are ported into ours (cc5c3898): MOVSX 0F BE/BF, moffs A0-A3, MOVD/MOVQ 0F 6E/7E, MOVUPS/MOVAPS 0F 10/11/28/29, and the 67, segment and F0 prefixes. Each has a case in tests/mmio_decode (Win32, PC: ALL PASS) and mmio_decode_x64_posix (Linux; not run yet, no Linux host up). The same commit fixes our length of a SIB with no base (mod 0, base 5), which missed its disp32. |
| Atomic voice mask | `voice_set_mask` CAS | B3 voice-mask fix | ours | Ours is atomic too, and its CAS skips writes that change nothing. |
| Infinite fog distance | `nv2a_fog_factor` returns edge_one ? 1 : 0 for isinf(d), b63fa47b | b1b3d6b0 | ours | Same result. |
| Colour clear marks the surface drawn | `clear_surface` sets drawn_offset and `surf_mark_written` | 907e30e8 `note_drawn()` | ours | The auto-merged block named symbols our executor does not have. |
| POSIX raster pool | our pthread pool | 04107347 second POSIX pool | ours | One pool. |
| Transform-constant fast path | `nv2a_pb_exec_run` batches 0x0B00-0x0BFF | d0841690 `exec_word` (`RECOMP_PB_CONST_FAST`) | ours | Our run executor already batches them. |
| CFG decode cache | `cache=` in disassemble_cfg, 9bdc3590/c3cc70c2 | `Disassembler(cache_cfg_decodes=True)`, abc31247/f56edf55 | upstream | Upstream first. Our lazy decode (`disasm_lazily`, 76ae8e67) stays and now also runs on the uncached path. |
| Narrow MUL/IMUL | `_lift_narrow_muldiv` | `_lift_product`, 47ea2b63 | upstream for MUL/IMUL, ours for DIV/IDIV | Upstream's product writes AX and DX:AX the same way and adds OF/CF. Upstream reverted its narrow div (1ce3d64b), so ours stays for 8- and 16-bit DIV/IDIV (the AM menu fix). |
| Thread host priority | `bridge_thread_host` (guest_sched) | Kung Fu Chaos priority fix | ours | `xbox_GuestPriorityOn` and guest_sched need it. |
| Strip winding | always swap odd triangles | `RECOMP_STRIP_ALT_WINDING` (638ebfa5) | ours | Ours always does it, so the switch is not ported. |

## Upstream review fixes taken
- Lifter (fdebc22b, 00e95184): flags are published at call, ret and tail-jump boundaries.
  A call sets the flag state to `eflags`, and `caller_flags` feeds `_incoming_flag_state`
  and `_join_state`. An entry that reads its caller's flags can become a g_eflags join.
  The per-edge `_jf` plan stays off the entry, so upstream's `edge_inits` is not taken.
  The joins (settle, lift_block, plan_blocks, rejoin) and the lock xadd/cmpxchg
  flag tracking stay.
- The ebp-at-calls guard is the union of both sides: tail jump, fallthrough and falloff
  (ours) and any call (8aadd8e7).
- x87 fnclex, ffree, fincstp, fdecstp, fnsave and frstor, plus MMX (27ce7839, 47ea2b63).
- Disassembler fixes f820d2f3, 0921bdea, 162d64c4, d4cbaaf2, 486b8005 and 641032cf.
  On BLiNX 2 the function set is unchanged (11,811). memmove_002D5800 keeps its range but
  has 261 instructions, not 268, after the resync.
  162d64c4 exposed a bad vector in test_spin_waits.py TWO_BLOCK: it jumped into the cmp.
  The vector is fixed.
- `+inf` w is treated as 1, like w == 0, in our `vsh_transform` (CPU path; b43e8dbf,
  f2a65814), and mirrored in the D3D11 and Metal screen-space epilogues (db0a4c10; the
  vsh-ss split hashes re-pinned in its follow-up commit). Before, the GPU epilogue
  multiplied by +inf and the triangle went NaN.
- Kernel and memory:
  - `NtCreateFile` status and the utility-drive cluster size (#263). Our deterministic
    pinned size answer now takes the volume's cluster, and so does the RAM cache.
  - `FILE_NON_DIRECTORY_FILE`, the fd limit, and the delete log.
  - `RECOMP_WAIT_LOG`, read through a new TRACE row `wait`.
  - `RECOMP_CS_MODE=guest`.
  - Heap block splitting, the RAM-alias physical names and 64 KB VA alignment. Our image
    page naming and the GuestUnprotect on free stay.
- APU: frame pacing (`RECOMP_APU_PACE_FRAMES`), the SSL advance switch, frame-gap stats and
  the idle-trap round robin. They are merged into our queue walk, our det pause and
  throttle, and our dry switch.
- docs/runtime/environment-variables.md (new upstream page). It is taken without the 17
  rows for keys our tree does not read; recomp_env.h stays the authority.

## Behaviour switches (upstream defaults kept)

| Key | recomp_env row | Default |
|---|---|---|
| RECOMP_APU_PACE_FRAMES | APU_PACE_FRAMES (CONFIG) | on |
| RECOMP_APU_SSL_ADVANCE | APU_SSL_ADVANCE (CONFIG) | off |
| RECOMP_HEAP_SPLIT | HEAP_SPLIT (CONFIG) | on |
| RECOMP_PHYS_RAM_ALIAS | PHYS_RAM_ALIAS (CONFIG) | on |
| RECOMP_VIDEO_WIDESCREEN, RECOMP_VIDEO_480P | VIDEO_WIDESCREEN, VIDEO_480P (CONFIG) | off |
| RECOMP_WAIT_LOG | `wait` (TRACE, old name kept) | off |
| RECOMP_PS_TEXT_CACHE | PS_TEXT_CACHE (CONFIG) | on |
| RECOMP_CS_MODE | CS_MODE (existing row, mode 2 = guest added) | unchanged |
| 64 KB VA alignment, case folding, FILE_NON_DIRECTORY_FILE | no switch | always on |

Each key has a row in cat/docs/env.md, which lists every key the runtime reads.

## Not ported
- nv2a_backend.h, nv2a_ffp_backend, present_sync, nv2a_vsh_interp.c, the DMA walk
  and upstream's executor tests: nv2a_pb_constants, nv2a_rhw0_quad (its +inf w case is
  covered by the port above, not by the test), nv2a_tex_filter, nv2a_pb_walk,
  nv2a_raster_batch and nv2a_ffp_backend. They drive upstream's executor API, which the
  fork does not have. The fork runs its own executor
  behind nv2a_pb_state.h, as in the v0.14 and v0.16 syncs.
- `RECOMP_TEX_BILINEAR` and `RECOMP_TEX_ANISO` (b21a4dee). Our CPU sampler already filters
  per the texture's mag and min modes (tent filter plus mips).
- SDL2 `RECOMP_FULLSCREEN` in fb_present_sdl.c, and the SDL2 input hotplug (09bff72a).
  The fork is on SDL3; present.fullscreen and event hotplug cover them.
- No XR2 pass.

## Semantic conflicts (found by the POSIX ctests and the PC build)
Run 1 had 13 failures; run 3 had 0 failures, 196 passes and 22 n/a or skips.

| Test | Cause | Decision |
|---|---|---|
| kernel_utility_cluster (new) | The RAM cache (on by default) answered a fixed 16 KB cluster | kernel_ramfs.c answers the init-flag cluster (`xbox_utility_sectors_per_cluster`, now exported) |
| kernel_bridge | Upstream's lookbehind layout has no NULL at base-4, and our rule (BLiNX 1/Spartan garbage thunks) needs one | test layout adapted |
| kernel_irql_abi | Upstream dropped the Windows-only refusal. On POSIX only "lower-to-16 is not counted" failed: a raising KfLowerIrql stays uncounted only with RECOMP_DISPATCH_GATE on, and the gate is off by default, where counting it is the design. Not the per-thread level (XBOX_THREAD_LOCAL): that check passes | the test sets RECOMP_DISPATCH_GATE=1 in its ctest environment and runs on POSIX (a1d9d95f) |
| kernel_io_apc | Upstream dropped the Windows-only refusal. The deferred case fails on POSIX: the shim's `wait_single` takes a K_FILE handle as always signalled, so the alertable wait on the file returns STATUS_SUCCESS and the signalled-object-wins rule (`bridge_user_apc_finish`) never runs the queued APC | POSIX refusal kept, naming the cause; follow-up 4.3 |
| apu_monitor | `sim_consumed_at` takes 4 arguments here (played_us) | pass NULL |
| apu_vp | Upstream's default case pins xemu's rule; our dry switch plays the re-armed list | ours kept, test expects the re-armed list |
| apu_phys_record | A 4096-aligned allocation owns whole pages here (8ba3620e) | test asks 16-byte alignment |
| kernel_file_delete_log (new) | Z: is RAM-backed by default | test runs with RECOMP_STORAGE_RAM_CACHE=0 |
| memory_regressions | HEAP_SPLIT carves small requests out of freed blocks | default expects the large request to fit; heap-split-off keeps the old check |
| kernel_memory_bridge_posix | 64 KB VA alignment; the priority gate is off on POSIX | expect the next 64 KB boundary; priority check expects 0 |
| usb_ohci_posix | Bus error, see the MMIO decoder row above | ours kept |
| cmake_d3d8_consumer (new) | With XBOXRECOMP_BUILD_D3D8=OFF the Metal present missed metal_compile.m; no test was registered | xbox_video compiles it when xbox_d3d8 did not; the fixture registers a test |
| enhance_menu | The new `wait` row lengthens the Debug page | page re-pinned (0xC75637C2) |
| reset_statics_doc | 31 new statics, 6 stale rows | docs/reset-statics.md updated (3021 objects, 0 unclassified) |
| d3d8_combiner_reuse (new, Windows only; found by the PC build) | Links d3d8_combiners.c alone, but the fork split the parser and HLSL emitter out | the test also links d3d8_combiners_parse.c and d3d8_combiners_hlsl.c (0e64ff5a) |
| (no test) d3d8_combiners.c | Raw `GetEnvironmentVariableA("RECOMP_PS_TEXT_CACHE")` | read through recomp_env |

## Others
- `.gitignore`, the root CMakeLists (upstream's XBOXRECOMP_BUILD_TESTS block) and
  recomp_types.h comments are merged from both sides.
- tests/mmx_integer takes upstream's check_c_source_compiles, which handles multi-arch.
- Speed: see tasks.md section 3. A flips/s drop of 25% or more, or frame ms at 1.5x or
  more, would block the merge. Neither happens (below).

## Flags across calls on BLiNX 2 (every_ret)
Upstream's call/ret flag publishing (fdebc22b, 00e95184) gives each image a set of
rets that must publish g_eflags (ret_live). When an indirect call site with live
returned flags, or an indirect tail jump, is reachable, `_flag_boundaries`
(translator.py) gives up and returns None. Then every ret publishes.

On BLiNX 2 one site trips this. The bytes 0x1D01C8-0x1D01DB in sub_001CFFE0 are a jump
table that is decoded as code: `cmc; call far [eax+eax]` at 0x1D01CD (a far call with no
target), followed by an `sbb` that reads CF. So all 7,685 functions with rets publish at
the ret: 13,440 "flags across call boundary" sites, against 25 on main. The extra
publishes are correct, only slower. The bench shows about 2% on Metal and nothing
measurable on D3D11, so the merge keeps upstream's plan as it is (upstream first). The
fix, a follow-up for upstream, is to skip far calls with no target, or bytes that no edge
reaches, when looking for live returned flags.

BLiNX 1's recomp reports 0 flag fallbacks and 0 g_eflags joins. Its gen shrinks from
2.96M lines (main, gen from toolkit 8882e68e, 2026-11-08) to 1.43M on the merge, with the
same 9,627 functions. That gap spans more than this merge.

## Speed (baseline 295dbc01 + cat f562a3d9, against the merge)
| host | attract | stage1 | story | worst frame ms |
|---|---|---|---|---|
| Mac Metal, flips/s median post/base | 44.6/45.4 (-1.8%) | 34.25/34.5 (-0.7%) | 52.9/54.0 (-2.0%) | p99 1.13x (attract) |
| PC D3D11 native, r3 (quiet) post/base | 35.9/35.9 | 33.6/33.6 | 49.8/49.8 | p99 equal |
| Deck D3D11 Proton post/base | 32.5/32.6 | 31.1/31.3 | 47.3/47.3 | p99 1.02x |

Details are in notes/upstream-sync-v0.18/bench/{mac,d3d11}.md. The Mac was shared with
other agents (load 11-29 on 14 CPUs). On the PC, rounds r1 and r2 overlapped build-all's
tree ship.
