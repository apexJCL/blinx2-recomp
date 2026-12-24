## Context

See the spike's design (`blinx2-online-coop`, branch
`spike/blinx2-online-coop`), D2 and its door table, and the archived
`2026-11-03-deterministic-mode` design (D1-D24). This change is P0a and
P0b of the spike. Decisions below are added as the measurements land.

## Decisions

### D1. The record and the hosts

- First record: clip2's poll-clock record from the tracker item
  (`runs/det-profile-bench/gates5/clip2/s1.pad`, 4078 polls, one
  player, ends on `@end` so `pad_quit` gives a guest-defined end). It is
  the longest det record we have and already replays 4/4 on the Mac.
- Then a 2-player co-op route recorded in the mode (pads 0 and 1 on the
  poll clock), entered through the game's own menus.
- Hosts: the Mac (M4 Max, arm64, Metal), the PC on Windows (x64,
  D3D11 native). Linux (the same PC on the Linux/Proton host) once it is booted there;
  the boot is never switched for this.
- One build per host from the same toolkit and cat shas and the same
  gen (regenerated once, gen key compared).

### D2. Determinism of guest state only

Lockstep compares guest RAM, never frames. Rendering may differ per host
(backend, scale, filters); only values the guest reads back must agree.
The state hash skips nothing the game owns.

### D3. Speed: the mode is faster than real time on both GPU hosts

clip2 record, 4439 polls, 90.7 virtual s (2026-12-23):

| host | backend | wall s | ring | walker | APU | state hash |
|---|---|---|---|---|---|---|
| Mac M4 Max | Metal | 58-60 | 20 | 9 | 11 | 19 |
| PC Ryzen 3700X | D3D11 | 85-88 | 25 | 10-13 | 15 | 35 |
| Mac | CPU raster | 224 | 22 | 171 | 11 | 20 |

The 7.3 flips/s of the old D24 was the CPU rasteriser: the det scripts
never set `RECOMP_PB_BACKEND`, and the Mac with no config draws on the
CPU. On a GPU backend the token ring (guest work in turn) costs 20-25 s
of 90, so the serialisation is not the limit. The per-poll full-RAM hash
(128 MB) is the largest single cost; lockstep exchanges inputs and checks
a hash every N polls (P1), so play pays for it rarely.

Without the hash a frame (two vblanks) takes 11 ms (Mac) or 13 ms (PC) at
the median; 95% of frames fit in 33 ms, and about 5% are over (stage loads
and shader compiles, up to 160-270 ms). Lockstep absorbs these with its
input delay and a catch-up after a load, as the console's own loads do.

`det_pace` (debug key, default off) holds each vblank step to the host's
60 Hz, so a faster host plays at the console's speed. Guest threads are
parked at a step, so pacing changes no guest state.

### D4. Cross-host doors and their fixes

Each fix is behind the deterministic mode, so stock runs are unchanged
except where noted.

1. **Float helpers.** Host libm transcendentals differ in the last bit
   (Apple libm vs musl: sin 4%, atan2 18% of random arguments; UCRT
   differs from both), the x86 `rcpss`/`rsqrtss` tables differ between
   Intel and AMD, and arm64 clang fuses `a*b+c` by default. Fix: the x87
   transcendentals through vendored musl (MIT, `third_party/musl-math`,
   built without contraction) when `portable_fp` is on (it follows the
   mode), exact `rcpss`/`rsqrtss`, and `-ffp-contract=off` for toolkit,
   game and gen. The contraction flag is the one stock change: arm64
   builds lose fused multiply-adds everywhere (goldens re-checked). Fixed
   old D16's poll-0 page `0x4D0000`. Cost on arm64, measured on a quiet
   Mac (M4 Max, 2026-12-24): det clip2 unpaced, Metal, 4438 polls, wall
   59.7 / 58.7 s with contraction on (2012 fmadd/fmsub in the exe) and
   58.7 / 59.2 s with it off (76): no measurable change, far from the 25%
   flag.
2. **File attributes.** Windows reports ARCHIVE (0x20), POSIX NORMAL
   (0x80); BLiNX 2 keeps it on a stack at a movie open. In the mode every
   host reports DIRECTORY or NORMAL.
3. **Occlusion timing.** Two PC runs parted at poll 1012 when the first
   had a cold shader cache: results later than the 8 ms settle budget
   were guessed and amended later. In the mode the tracker waits for every
   result (2 s bound, logged) and never guesses.
4. **Occlusion counts by backend.** With 1-3 the Mac (Metal) and the PC
   (D3D11) agree for 1019 polls, then one visibility count differs by one
   sample (0xAEB vs 0xAEC): rasterisation rules differ in the last pixel.
   Over clip2, exact counts part at poll 1882; `occ_bool` (visible or
   hidden) and `zpass_fixed` both match on all 4439 polls.
   **Decision (the user, 2026-12-24): co-op forces visible/hidden.**
   `occ_bool` unset follows the deterministic mode on every backend
   (`=0` keeps counts there); stock keeps exact counts. Flares still hide
   behind walls; partial fades are lost while playing online.
5. **x87 NaN sign.** arm64 makes the positive default NaN, the x87 and
   x86 the negative indefinite; BLiNX 2's stage-intro particles overflow
   to NaN (poll 1046). With portable floats `RECOMP_FP_PC` rewrites the
   positive default NaN as the indefinite, and so do fptan's second push
   (`recomp_x87_fptan_push`), fyl2x and fyl2xp1 (`recomp_x87_fyl2x`,
   `recomp_x87_fyl2xp1`: 0 * inf, a negative logarithm), which the lifter
   emits, and the x87 trig of +-inf (`recomp_x87_sin`, `_cos`, `_sincos`,
   `_tan`) and fprem's invalid cases (`recomp_fprem` of inf or by 0, which
   went through the host's `remquo`). `recomp_fscale` returns C's `NAN` for
   0 by +inf and inf by -inf: a positive NaN, the same on every host, so
   lockstep holds, though x86 hardware stores the indefinite there. Left as
   is: no title is known to read that NaN's sign.
6. **SSE NaN sign.** The same for SSE on arm64: the lanewise packed ops
   and the scalar forms (`recomp_addss` and the rest, which the lifter now
   emits) write a NaN made from two numbers as the indefinite, counted
   and logged (`[TIME] portable floats: N SSE NaN(s)`). x86 hosts keep the
   plain operations, which already behave so. The exact `rsqrtss` of the
   mode takes its root through `recomp_sqrtss`, so a negative input gives
   the indefinite too, as the hardware estimate does.
7. **Residue: NaN operands.** One NaN operand propagates quieted on both
   ISAs, so it agrees. Two NaN operands, or an sNaN beside a qNaN, do
   not: x86 SSE returns the first source's (the x87 the larger
   significand's), arm64 prefers the sNaN, then the first operand, and a
   compiler may swap a commutative operation's operands, so which payload
   survives can differ between hosts. Fixing it would mean a check on
   every operation; titles rarely carry two distinct NaNs into one, and
   none of the records do. P1's per-poll hash in the session catches it
   as a desync if one ever does.


### D5. The 2-player record

`runs/ITEM/2p/coop2p.pad` (7800 polls, 130 s): a new game from the
title (Story Mode, Start Game, the opening skipped, the Locker Room's
default team), save slot 1, 2P MODE, Novice, player 2 joins with START,
then the hub's first drill with both pads pressing (seeded random sticks
and buttons on pads 0 and 1). The drill is turn-based, so pad 1 is read
but player 1 plays; it is a two-player session (two players registered,
both ports polled). Mac Metal x2, Windows D3D11 under GE-Proton on the PC's the Linux/Proton host boot x2,
and the native Linux build (dxvk-native D3D11) x2 on the same boot: all six
identical on every poll, with the mode's visible/hidden rule. Native
Windows waits for the PC's next Windows boot.

### D6. The gate command

`<game> det replay RECORD [--ref LOG]` runs this host's build on a record
(headless, silent, empty hdd and save, `deterministic`, `state_hash`,
`pad_quit`) and compares against a reference with the toolkit's
`tools/det/compare.py`; `<game> det compare A B` compares two logs. A
match needs every common poll equal, at least `--min-polls`, and the last
polls within `--tail` (a host logs a poll or two after `pad_quit`).

## Handoff to P1

From the P0 review (2026-12-24). P0 shows that the mode computes the same
guest state on the Mac, the PC under Proton and native Linux, from one
record. Lockstep play still needs:

- **Desync detection and resync.** The per-poll state hash exchanged every
  N polls; on a mismatch, a RAM snapshot from the host and a resync. The
  2 s occlusion settle timeout (`NV2A_OCC_EXACT_US`, D4 item 3) counts as a
  desync event: a host that gives up waiting has guessed a result.
- **Native Windows.** The 2P record's match on native Windows (D3D11), at
  the PC's next Windows boot; P0 used Proton as the x64 Windows stand-in.
- **What the records do not cover.** Simultaneous 2P play (the drill
  is turn-based), real audio output (the runs were silent or dummy),
  non-default settings, and mods.
- **Handshake.** A hash of the config and the mod set (with versions), so
  two peers with different settings or mods refuse to start.
- **Mods.** Mod code that computes guest state with transcendentals goes
  through the portable helpers (`recomp_sin` and the rest), not libm.
- **Saves and hdd.** The peers start from the same save and hdd contents
  (synced or a fresh profile), since both feed guest state.
- **The mode in a player build.** `deterministic`, `portable_fp` and
  `occ_bool` are DEBUG-tier keys; online play sets them in code or
  promotes them out of DEBUG.
- **Integer division by zero.** x86 traps (the guest's handler or a
  crash), arm64 returns 0: a title that divides by zero would part. Audit
  or emulate the trap.
- **GPU writes to guest RAM.** Audit every path where the GPU backend
  writes guest memory (readbacks, report values, render-to-texture copies
  the title reads) for backend-dependent bits, as the occlusion counts
  were.
- **Host libm audit.** Any direct host libm call left in toolkit or game
  code that feeds guest state (`remquo` in fprem was one, found in the P0
  re-check) goes through a portable helper or `recomp_fp_nan`.
- **Pacing.** `det_pace` with input delay and catch-up: a host that falls
  behind catches up without breaking lockstep, and the input delay hides
  the round trip.

