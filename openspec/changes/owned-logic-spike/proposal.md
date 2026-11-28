## Why

The user asked on 2026-11-11 for a spike on porting the BLiNX 2 game logic to owned source code. The goal is to own the game's frame loop so that it can run at 60 fps: "fully control the process so we can support 60fps". The same day the user set the language: modern C, or C++ if it helps at all (not Rust).

What blocks 60 fps today (fps-modes-spike, cat `spike/fps` 4abc2fb; `fps60-ways-spike`):

- Stage logic, the player, the camera, animation, particles, AI and event timers all advance a fixed 1/30 s per rendered frame. Every engine-side lever (the step variable, the wait count, the vblank rate, the swap interval) plays the game at 2x.
- A real 60 fps patch over the lifted code (mod60) needs an estimated 300 to 800 patched sites (XL, parked as the tracker item). The tracker item counted 1,334 same-address float integrators (`fld; fadd/fsub; fst(p)`, a wider pattern than mod60's 879) and 1,668 `inc`/`dec` on memory in BLiNX 2's code.
- The other route keeps the logic at 30 fps and interpolates the rendered frames (fps60-ways route A, ranked first by the tracker item). It adds latency and can show artefacts, and input still runs at 30 Hz.

What we run today:

- `blinx2 analyze` and `blinx2 recomp` lift the XBE's x86 to C: 11,811 translated functions in `src/recomp/gen/` (the header of `recomp_funcs.h`, main gen of 2026-11-05) (the tracker item's table counts 9,395 `.text` functions and 854,216 instructions). The code keeps the guest machine's shape (global registers, `MEM32` guest memory, flag variables). Its timing is baked in as constants and per-frame counters, spread over many functions.
- About 2% of the functions have names (`config/symbols.toml`: 250 function names among 453 entries).
- Hand-written replacements already exist. `src/recomp_manual.c` defines 24 `sub_` functions that gen skips or wraps (`sub_X_gen` keeps gen's body), and the mods hook gen functions through `names_hooks`.
- Cat and the toolkit build as C11 with clang only (Apple clang on the Mac, llvm-mingw for Windows). The tracker item (`toolkit-language-assessment`) recommended a C17 baseline with selected C23 features, and C++ only for leaf islands behind a C header.

Owned source code can take a time step (`dt`, applied as a step `k` of 1 or 0.5 original frames) where the lifted code has constants. Then 60 fps becomes a change to code we own, not hundreds of patches over generated code. This spike finds out what owning that logic costs, and how far a partial port gets.

The tracker item ranked interpolation first and parked retiming for both games, funding store tracing on BLiNX 1's player block (its task 2.6.1). This spike tests whether owning the logic changes that ranking. The tracer is one toolkit build; the tracker item's BLiNX 1 run reuses it.

## What Changes

This is a spike plan. It changes no behaviour and has no spec deltas (`skip_specs: true`).

- **Map the clock (task 1).** Build the store-tracing generator option (fps60-ways task 6, funded on 2026-10-17 and not yet built). Use it to list the slice's writers first, then every function that advances state by a fixed per-frame amount. Group them into subsystems and size each one in instructions.
- **`design.md` rates four routes** by 60 fps quality, effort, risk to stock behaviour and legal cost:
  - A: a full port of the game logic with a `dt`-driven loop;
  - B: a port of everything that ticks (the gameplay layer), the library staying gen;
  - C: mod60 patches over gen, with no port;
  - D: no port, interpolation only.
- **A vertical slice in modern C (task 2):** port the camera follow, then the player's movement, to `dt`-driven code. At 1/30 s it must match gen exactly, against the toolkit's x87 model. At 1/60 s it must stay within stated bounds of the 1/30 s trajectories on a recorded input replay.
- **A C++ check (task 3, only if it helps):** rewrite one piece of the slice in C++20 behind a C header, where C was awkward, and keep it only if it is clearly better.
- **Write-up (task 4):** an estimate for the whole port from the slice, a recommended route, and the user's decisions.

## Capabilities

### New Capabilities
- None. A route that passes gets its own change with requirements (for example `fps-60-logic`).

### Modified Capabilities
- None.

## Impact

- Docs only: `openspec/changes/owned-logic-spike/`. The slice and the tracer prototype run in their own worktrees and are not merged by this change. The tracer may merge on its own as fps60-ways task 6, which serves the free camera and the mods as well.
- No new toolchain. Modern C builds with the clang both build legs already use. The owned sources get their own C standard (C17, or C23 where both clangs support the feature) and float flags, while gen and the rest of cat stay C11. C++ is used only if task 3 justifies it, and then the build has to link the C++ runtime on both legs.
- A hand port of game logic is decomp-style code derived from the game. It is not generated on the player's machine from their dump, the way gen is. The write-up says what a port would put in `blinx2-recomp` against what stays local. Game data never goes in any repo.
- Stock behaviour does not change. The stock build runs gen; the port runs only when `fps.mode` (`RECOMP_FPS_MODE`, pinned `lock30` by `game.toml` `[golden] enhance_stock`) takes a new spike value. Goldens run at stock. 60 fps is opt-in behind `XBOXRECOMP_ENHANCE`, default off.
- The Deck: the tracker item found that the Deck holds BLiNX 1 stage 1-3 only just at 30 fps (p95 33.7 ms), so 60 there is not expected by any route. This spike targets Metal and native Windows D3D11.
- Related: the tracker item (60 fps reassessment, In Review; its store-tracing decision is this spike's task 1.1), `fps60-ways-spike`, fps-modes-spike (`mod60.md`), the tracker item (mod60), the tracker item (language assessment), the tracker item (free camera, `V_game` found), the det mode and replays (`det-profile`), the tracker item (gen names), `mod-connectivity-layer` (the hook seam).
