# Kick-wait policy arms against the governor's clock-down

## Why

Under Proton the NV2A walker thread (`nv2a-ack`) sleeps 18-22 ms of each
33 ms flip in its kick wait, the ack loop's ~50 us nap (NtDelayExecution
under Wine). The tracker item found its core at the 2.0-2.25 GHz floor in two thirds
of the samples on the Linux/Proton host (Ryzen 7 3700X, schedutil, tuned profile
`balanced-bench host`), while its decode costs 3.8-4.4 ms a flip there against
about 0.7 ms for the same functions on the Mac. The question is whether the
clock-down is the lever behind that figure, and which wait policy, if any,
the walker should use.

## What changes

- **Toolkit, `host_time`:** two more nap modes for `xbox_HostNapNs`:
  - `XBOX_NAP_YIELD`: `SwitchToThread` (Wine: `sched_yield`) until the
    nap's end, so the thread stays runnable without holding the core from
    others;
  - `XBOX_NAP_SPINDELAY`: a hot nap spins, a cold one is the delay.
- **Toolkit, ack loop:** `RECOMP_DEBUG=kick_nap=yield` and
  `kick_nap=spindelay[:US]` select them. Under spindelay a nap is hot for US
  (default 500) after the walker's last walk or kick ack; a flip hold does
  not count as work, so the hold sleeps.
- **Default unchanged.** The modes are opt-in A/B arms; the host default
  (`delay` under Wine and POSIX, `hybrid` on native Windows) stays.
- **Docs:** the `kick_nap` row in `docs/env.md`.
- **Measurement:** `notes/ITEM/clock.py` reads the walker thread's
  effective clock without root (perf_event_open cycles:u over task-clock),
  since turbostat's aperf/mperf needs the MSR device.

## Not in scope

- Changing a host's governor or tuned profile from the game.
- Making a nap mode the default: that follows the results in `design.md`.
