## Context

`kernel_guest_cpu.c` keeps the guest CPU under `s_lock` (a critical section). Waiters sleep on one condition variable, `s_cv`, with a 2 ms timeout, and re-check their condition when they wake:

- FIFO (the lock without `guest_sched`, BLiNX 2): `s_free && my == s_head`.
- `guest_sched` (AM, the ADX titles): `s_free && sched_best() == &w && (valve || sched_soft_ok(...))`.

Seven places call `WakeAllConditionVariable(&s_cv)`: `guest_cpu_handoff`, `guest_cpu_soft_release` (only when the call may block), `xbox_GuestCpuBlocked`, `sched_kick` (after each priority change, suspend or resume), the valve, and a waiter leaving for an unwind. Only one waiter can take the CPU after any of them, but all of them wake. AM's ADX workers make about 14,000 of these events a second with four or five waiters.

When a waiter wakes and the CPU is held, it also raises the preempt request (`g_xbox_guest_cpu_preempt`) if it wants the CPU (`sched_wants_cpu`: a higher level, the +1 wake boost of a barger, or an equal level past the quantum; FIFO: a barger, or past the quantum). The holder clears that request at each hand-off and refusal, so a broadcast also re-raises the request for every waiter that still wants the CPU.

## Goals / Non-Goals

Goals: one wake per event, to the waiter that can take the CPU; no wake for a priority change or suspend that changes nobody's turn; the same order, quantum, soft window and valve; no lost wakeup; a ctest that hammers the races, also under TSan; the guest threads on the big cores on Android, beside the APU frame thread, without audio underruns.

Non-goals: fewer hand-offs. ADX's hand-offs are the title's own scheduling, and the console made them too. The D7 gaps (a higher thread spinning on work the console did in an ISR) remain the valve's.

## Decisions

**D1. A condition variable per waiter.** Each host thread has its own `CONDITION_VARIABLE` (thread-local, created on its first wait). A waiter links a record (`GuestSchedWaiter`, now used by both queues) holding a pointer to it into the wait list, and sleeps on it with `s_lock`, still with the 2 ms timeout. `wake_next()` signals only the waiter that may take the CPU: `sched_best()` with `guest_sched`, the list's head without it (the FIFO list is in ticket order and only its head leaves it, so the head holds `s_head`). It replaces every `WakeAllConditionVariable(&s_cv)`; `s_cv` goes.

No wakeup is lost, by the usual condition variable argument. Every change to what a waiter's condition reads (`s_free`, `s_granted`, the list, a level, a suspend count, `s_soft_*`, the valve) is made under `s_lock`, and every wake is sent under `s_lock` after the change. A waiter checks its condition under `s_lock` before each sleep. So a waiter that misses a signal, because it was not asleep (it was between waking and re-locking, or printing a line in `sched_say_unlocked`), checks the condition again before it sleeps. A waiter that is not chosen gets no signal. Its condition can only become true by a change made under `s_lock`, and that change calls `wake_next()`, which picks it if it is now the best. The exception is time: `sched_soft_ok` turns true when the soft window ends, and the quantum and the valve count time. The 2 ms poll covers those, as it did before (a soft release that may not block woke nobody before either).

Cases checked:
- The woken waiter is overtaken before it runs. A higher thread barges in (it takes the CPU, and the woken waiter sleeps again), or a priority change or suspend makes another waiter best. The second is a change under `s_lock`, so `sched_kick` wakes the new best (D2).
- The woken waiter leaves for an unwind. `sched_take`'s unwind path calls `wake_next()` when the CPU is free.
- A waiter times out. It checks its condition and sleeps again, as before. A timeout and a signal look the same to it.
- A waiter is suspended or resumed, or its priority changes, while it waits. That goes through `sched_kick` (D2).
- A new waiter arrives at a free CPU. It checks its condition before sleeping, so it takes the CPU itself if it is the best.
- Thread end. The record is unlinked before the thread leaves `sched_take`. Only linked records are signalled, under `s_lock`, so a signal never reaches a dead thread's variable.

The condition variable is never destroyed. Win32 has no destroy, and the POSIX shim's `cv_lazy_init` allocates 48 bytes once per thread. Guest threads are few, and an unwind restarts them only at a reset.

**D2. A wake only for a waiter that can take the CPU now.** `wake_next()` signals the chosen waiter only when it would pass its own test at once. With `guest_sched` that means the valve's turn is its own, or the last soft release lets its level in (`sched_soft_ok`, evaluated for that waiter's thread). Otherwise it signals nobody. The waiter that a short call keeps out is let in later by the change that lets it in, which wakes it then, or by its poll once the window ends, as before. `sched_kick` (after `xbox_GuestSchedSetBase` or `xbox_GuestSchedSuspend`) wakes nobody while the CPU is held: it sets the preempt request as before (a suspended holder, a waiter above the holder), plus the waiters' own requests (D3), and the next hand-off wakes the waiter. When the CPU is free, it calls `wake_next()`. ADX raises and lowers its own priority inside a short call (ordinal 143), with lower waiters queued. Every one of those kicks woke every waiter before. Now none wakes anyone, and they are counted as kicks that changed no turn.

One rule is new. A thread back from its own short call that cannot take the CPU back, because another thread lowered or suspended it meanwhile, ends its soft release when it queues (`s_soft_tid = 0`) and wakes the best waiter. Before, the CPU stayed free until a waiter's poll found the 2 ms window over. On the console the dispatcher ran the best ready thread at once. The ctest's 30 s poll found this as a stall: with the broadcast, a kick had often happened to wake the waiter.

**D3. The waiters' preempt requests are raised for them.** Before, a broadcast woke every waiter, and each one re-raised the preempt request if it wanted the CPU and found it held. Now the thread that takes the CPU after a wake event (`s_rewake`, set by `wake_next()`) and `sched_kick`, when the CPU is held, scan the list and raise the request if any waiter wants the CPU. They use the same tests as the waiters' own loops (`sched_wants_cpu` or the valve; FIFO: a barger, or past the quantum). Before, the result depended on whether the other waiters ran before or after the take. Now it is always "after", the common case. The 2 ms poll still re-raises the request after a refusal, as it did before.

**D4. Android placement (measured on the Moto, tasks 3).** `thread_place` learns `bigN`, the n-th big core in cpu order, beside `big` and `little`. Two candidates, measured:
- (a) `guest-main:big+guest-worker:big+apu-frame:big1`: guest threads on both A76s, the APU frame thread on the second.
- (b) `guest-main:big0+guest-worker:big0+apu-frame:big1`: one A76 for the guest threads, which run one at a time under the lock anyway, and the other for the APU frame thread.
Measured (tasks 3.3): (b) is the default. It gives the 30 fps movie, 53-56 flips/s, no starves and 1-5 underruns. (a) costs the audio (22-27 underruns, starves), as `guest-worker:big` did in the profile. The old placement keeps flips at 60 but the movie at 19-21 fps. A third arm, (c), left guest-main to the scheduler, and the valve fired in both of its runs. On a SoC with one prime core (1+3+4: `big` is only the top `cpu_capacity`), `big1` does not exist and the APU frame thread stays unplaced, rather than share the prime core with the guest threads as a fallback to the last big core would: that layout is unmeasured, and (a) shows that sharing an A76 with the APU frame thread costs the audio. `thread_place_pick` (`src/platform/thread_place.h`) holds the choice and `tests/thread_place` checks it on both layouts. It applies only on Android, and only with `RECOMP_GUEST_LOCK=1` (read from the environment table at placement time, so a game that sets the lock in `main` is seen). Without the lock, the old default (`guest-worker:little`, measured on BLiNX 1) stays. `RECOMP_DEBUG=thread_place=...` still overrides both, and `=none` places nothing. `RECOMP_GUEST_CPUS` (the one-core pin, applied after `thread_place`) is the third candidate, (b) by another key, and is measured too.

**D5. The APU frame thread's name.** `mcpx_apu_frame_thread` calls `xbox_log_thread_role("apu-frame", 0)` first. It runs no guest code and is not pinned (`xbox_GuestThreadPin` applies only to guest-main and guest-worker). The role renames the OS thread only off Windows: on Windows `qemu_thread_create` already names it `mcpx.apu_thread`, the name the `audio` spec requires so it can be found under Wine; on Linux and Android a new thread inherits its creator's name, which showed it as a second `guest-main`.

**D6. The 2 ms soft window** is measured after D1-D4 on the phone: soft admissions past 2 ms (`[PACING] soft admissions`) and the time-critical breach lines. It changes only if they show it limits AM (tasks 4).

**D7. Counters.** `[PACING]   guest wakes: N sent, M kicks without a change of turn` is a new line under the guest sched line, so the existing lines' parsers (the CLI's ADX notice, `summ.py`) are unchanged. The ctest reads the counters through `xbox_GuestCpuWakeStats`.

## Risks

- A wake that D1 misses would show as a wait up to 2 ms longer, not a hang, because of the poll. The ctest checks the throughput and the longest wait against the broadcast's.
- BLiNX 2's FIFO changes too: one wake per hand-off. Goldens on Metal and native D3D11.
- D3 makes the re-raised preempt request deterministic, where it was racy before. An equal-level barger behind the new holder now always asks it to give way. This is what the boost model says (D5 of `guest-priority-scheduling`).
