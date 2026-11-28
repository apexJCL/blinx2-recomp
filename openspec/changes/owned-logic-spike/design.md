## Context

### The clock today (from `spike/fps` 4abc2fb, `fps60-ways-spike` and the tracker item)
- **The main loop.** `sub_0005F960` stores, per frame, the wait `[0x3FD344]`, the step `[0x3FD33C]` = `[0x3FD340]` (2 in 3D scenes, 1 in menus) and the pad divisor `[0x4AC760]`. It polls input, runs update and draw in one call (`sys_frame_update`, `sub_00062FB0`), spins at `0x60475` until the vblank count `[0xAE7388]` reaches the wait, and swaps. Menus run at 60 fps (wait 1), 3D at 30 (wait 2).
- **Gameplay ignores the step.** The player, the camera, animation, particles, AI and event timers advance a fixed 1/30 s per frame. At step 1 and wait 1, a stage plays at 2x. `sub_0021C510` doubles two pad-repeat counters when the divisor is 1.
- **Time control.** 20 rate stores (`0x65C65` to `0x66DA8`) drive the world clock `[0xEC4C14]` and the HUD timer `[0xAE7428]`. Halving them fixes the timer and nothing else.
- **Known state:** the camera `[0x4B271C]` (eye `+0x2C`, angles `+0x0C..+0x14`) and its view `0xA72380`; the per-model W·V ring `0xAAF450`. The player position `0xAE7744` and its copies are outputs, rewritten each frame from a player state not yet located (`mod60.md` §1b).
- **Size of the clock** (the tracker item's timing metrics): 1,334 same-address float integrators and 1,668 `inc`/`dec` on memory in BLiNX 2. Not every one is a per-frame clock; task 1 sorts them.

### What gen is (cat main b81acfab)
- 11,811 translated `void (void)` functions (`recomp_funcs.h` header, main gen of 2026-11-05) over global guest registers and guest memory (`MEM32(0xADE76C)`), with x86 flags in `_fa`/`_fb`/`_fas`/`_fbs`.
- **The x87 model.** A `double`-backed stack. Gen wraps every x87 result in `RECOMP_FP_PC`, which rounds to 24 bits only when the control word's PC field is single. The runtime starts at `0x037F` (PC 64-bit, toolkit `src/kernel/xbox_memory_layout.c:2974`) and gen's 30 `fldcw` sites (32 grep lines, two of them comments) restore saved words. So in practice every op runs in `double` and rounds to `float` only at a dword store (`MEMF`).
- The seam for owned code: `exclude_manual`, one file (`src/recomp_manual.c`, `game.toml:135`, 24 `sub_` functions, 16 of them wraps). `manual_scan.py` and the CLI's `hooks.py` read only that file, so a `sub_X` defined elsewhere links as a duplicate. A plain definition replaces gen's; the wrap form (`extern void sub_X_gen(void);`) keeps gen's body under `sub_X_gen`, so a wrapper can pick gen or the port at run time. Also `names_hooks`, the mods' pre and post hooks, and the dispatch table for indirect calls.
- **One owner per function.** The CLI rejects a function that is both hooked and defined or wrapped by hand (`hooks.py`). Gameplay functions already carry mod hooks (`game.toml` `hook_functions`): `ent_enemy_update_all` `0x4E700`, `tc_crystal_collect` `0x8BFD0`, the sphere query `0x1636C0`, the triangle test `0x165630`, `ent_player_update` `0x176150`, `ent_player_gun_fire` `0x1A0260`. The free camera wraps the view builders `sub_000292A0` and `sub_0021B1F0` and swaps the camera's eye and angles around them.
- Names: 250 function names among 453 entries in `config/symbols.toml`, about 2% of the functions.
- Determinism: the det mode replays sessions identically: BLiNX 1 and B3, and BLiNX 2 clip2 four times identical (`det-profile`, TASKS.md "Deterministic mode", 2026-11-03). A replay of recorded input is the base for comparing two runs.

### What 60 fps needs from owned code
1. **A step.** Every per-frame advance takes the step `k = dt / (1/30)`, exactly 1.0 or 0.5 (1/30 s has no exact binary value, so a port in seconds, `vel_per_s * dt`, cannot reproduce gen's per-frame constants). Per-frame constants stay per frame (`x += v * k`); a decay `f` becomes `pow(f, k)`, short-circuited at `k == 1`. This covers positions, velocities, accelerations, timers, animation frames, spawn and decay rates and camera smoothing.
2. **Bounded behaviour at 1/60 s.** Two 1/60 s Euler steps do not reproduce one 1/30 s step under acceleration (a jump apex differs by about g·dt²), and no form is both bit-exact at 1/30 and identical at 1/60. So each integrator keeps the original form, exact at `dt = 1/30`, and accepts a bounded divergence at 1/60: apex height within 1%, landing within one original frame, horizontal position within one 1/30 s displacement at every matching game time. The maximum is reported.
3. **Exactness at 1/30 s, against the toolkit's model.** Every intermediate is `double`, rounded to `float` only where gen stores a dword, with `RECOMP_FP_PC` applied per op as gen does. The same op order, RNG draws and memory writes. A port written in `float` is not exact.
4. **Data layout kept.** Saves, game data and every gen function that is not ported still read guest memory. So a ported subsystem keeps its structures where they are, at least until all their readers are ported.
5. **Every writer owned.** Gen also writes ported state: collision response, knockback, event teleports, time control's record and rewind. A slice covers or hooks every writer of its state that the tracer lists.
6. **Rendering at 60.** `sys_frame_update` is update and draw in one. At wait 1 it runs twice per original frame, so everything that ticks and is not ported runs at 2x.

## Routes

### A. Full port of the game logic (decomp-style)
- Port all of the game logic to owned source with a `dt` loop. The toolkit runtime (kernel HLE, NV2A, APU) stays as it is.
- **60 fps quality:** the best. Logic, input and rendering at 60, no interpolation artefacts.
- **Cost:** XL+. Every function must be understood, not translated, at 2% naming. Years of single-agent work.
- **Risk:** exactness at 1/30 s across the whole game. Any slip breaks goldens.
- **Verdict expected:** only reachable as the end state of route B.

### B. Port the gameplay layer
- Because update and draw share one frame call, a shippable B ports everything that ticks: player, camera, enemies and AI, particles, animation, events, time control, the HUD, and the EVB, camera-path and motion interpreters (`mod60.md` §2). What stays gen is the library (`nj_`, `lib_`, `d3d_`, the XDK and CRT), menus and loading.
- **60 fps quality:** as route A in gameplay. A missed site shows as a part of the game at 2x, so the replay check must cover each subsystem.
- **Cost:** B is close to A in gameplay; the saving is the library, not the game. Task 1.3 measures it: functions and instructions reachable from `sys_frame_update` in scenes 4, 0xA and 0xB, minus the library. Probably XL. Each subsystem can still land behind the opt-in key.
- **Shared layer:** the store tracer and the replay harness are toolkit and CLI, and serve every game. The ported logic is BLiNX-2-only and goes in the game repo, as mods do.

### C. mod60: patches over gen, with no port
- Patch each clock site in the lifted code (constants, counters, rates) through hooks and pokes.
- **Cost:** 300 to 800 sites (fps-modes-spike), XL. Each patch is on code nobody owns. fps60-ways task 6.3 re-estimates it from the tracer's writer lists.
- **Compare with B:** B rewrites a function once and owns it. C patches its constants and keeps its integrator, which is exact only at 30. For any site that integrates (positions, velocities), a patch is a rewrite in all but name. So C is cheaper only where the clock is a plain constant or counter.

### D. No port: interpolation only
- fps60-ways route A: logic at 30, rendered frames interpolated to 60. The tracker item ranks it first for both games.
- **60 fps quality:** smooth motion, input still at 30 Hz, +16.7 ms latency, artefacts on unmatched draws and particles at 30.
- **Cost:** L (probe, Metal prototype, D3D11 mirror). No game code changes.
- **Note:** B and D do not exclude each other. D can ship first and B replace it subsystem by subsystem.

### Language: modern C, C++ only where it helps
- **Modern C is the default** (the user, 2026-11-11). The owned sources live in cat `src/logic/`, built as their own CMake target with `C_STANDARD 17`, plus C23 features where Apple clang and llvm-mingw's clang both support them (both carry `constexpr`, `typeof`, `nullptr`; a configure test checks). The tracker item checked that the toolkit compiles unchanged as C23. Gen and the rest of cat stay C11. The useful features:
  - fixed-layout structs, with `static_assert` on every offset and size against the guest layout, read and written through `memcpy` accessors (a typed struct view over the guest byte array breaks strict aliasing, and `_Generic` does not fix that);
  - `typeof`, `constexpr` (C23), `[[nodiscard]]` and `[[maybe_unused]]`, `nullptr`, and designated initializers for tables;
  - `_Generic` for typed guest-memory accessors (`gp_f32`, `gp_u16`) without macros that hide the type;
  - one step type (`k`) and one integrator header, so every subsystem advances time the same way.
- **Float flags.** The target builds with `-ffp-contract=off` and `-fno-strict-aliasing`. Apple clang contracts `a*b+c` into an FMA on arm64 by default; gen escapes it by its one-op-per-statement shape, and no main cat or toolkit target sets the flag (only two toolkit test targets do). A hand-written `pos = pos + vel * dt` would match gen on Windows x86-64 and differ on the Mac.
- **Why C first:** the same language as gen, `recomp_manual.c`, the mods and the toolkit; no new toolchain, no FFI, no C++ runtime to link; the x87 helpers and guest-memory macros are called directly; the wizard needs nothing new.
- **C++20, only if it helps** (task 4.2's rule: `CXX` per target, behind a C header, the island named in TASKS.md). Possible gains are strong types for guest addresses and units (seconds against frames), and RAII for guest-state guards. Costs: libc++ (the Mac links the system one; llvm-mingw links it `-static` or ships `libc++.dll` and `libunwind.dll`), exceptions and RTTI off, the same float flags, a C header at every boundary, and a second style in the repo. The tracker item found 12 compile errors outside the D3D8 layer for C++20, so mixing is possible but not free. Task 3 tries it on one piece of the slice.

### Shared notes
- **Publishing.** A port is code derived from the game, much larger than `recomp_manual.c` and the mods today. The write-up lists what would go in `blinx2-recomp` and what would stay local, for the user's decision. Game data never goes in a repo.
- **Stock unchanged.** Each ported function is a wrap in `src/recomp_manual.c` that calls the port in `src/logic/` through a C header. It calls `sub_X_gen` unless `fps.mode` (`RECOMP_FPS_MODE`) is `logic30` (the port at `k = 1`, for the harness) or `logic60` (the port at `k = 0.5`, step 1, wait 1). No new key: the spike branch adds the two values to `fps_modes` (`src/main.c:1425`) and updates the two `docs/env.md` rows (`:116`, `:410`) and the `recomp_env_game.h:43` text. Without the enhancements layer the wrap always calls gen. The stock build runs gen, and `[golden] enhance_stock` already pins `lock30`, so goldens never run the port.
- **Hosts.** Metal and native Windows D3D11 are the targets. The Deck is not expected to hold 60 by any route, so its gap goes in TASKS. Both GPU backends must agree.

## Decisions
- **Map the slice first, the whole clock alongside.** Task 1.2 (the camera's and player's writers) gates the slice. Task 1.3 (the full map) gates the route estimate, not the slice.
- **The slice proves both properties:** exact at 1/30 s against the toolkit's model, bounded at 1/60 s, on the same recorded input.
- **Camera first.** Its state is located; the player's is not. A 60 Hz camera over a 30 Hz player judders (C1), which is fine for a method test.
- **Modern C by default, C++ by evidence** (the user, 2026-11-11).
- **Against the tracker item.** It ranked interpolation first and parked retiming; this spike tests whether owning the logic changes that. Its BLiNX 1 store-tracing run (2.6.1) reuses this spike's tracer.
- **The prototypes are not merged.** A route that passes gets its own change. The tracer can merge on its own as fps60-ways task 6.

## Open questions for the user (answered at the write-up)
1. Ship interpolation (D) first as a stop-gap, or wait for owned logic (B)?
2. If the port grows, does it go in `blinx2-recomp` or stay local?
3. If task 3 shows C++ helps, is a C++ island in cat acceptable?
