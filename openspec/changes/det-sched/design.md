## Context

Det mode passes the guest CPU as a token round a ring of guest threads;
when every thread is idle, the thread holding the token steps: it grants
the GPU ack thread a catch-up, or the timer, USB and APU threads their
vblank passes, and waits for each (`device_round`). All of it ran under
one lock `s_lock` and one condition variable `s_cv`.

The spike (toolkit `spike/det-cost` 4fffb9f6) prototyped each change
behind debug keys (`det_park=all|direct|spin`, `det_apu_batch`,
`det_affinity`). This change keeps what won and drops the switches.

## Decisions

### D1. Direct wakes only

`s_slot_cv[DET_SLOTS]`, `s_dev_grant_cv[n]`, `s_dev_done_cv[n]`. Each has
one waiter at most: a ring slot's thread, a device's thread, the stepper
(one at a time, since it holds the token). So `WakeConditionVariable` is
enough; `pass_locked(-1)` (the ring left empty) wakes nobody. The
predicates and the token are still read and written under `s_lock`, so
the order is what it was. An unwind (`xbox_GuestDetUnwindWake`) and a
device leaving wake every variable (`wake_everyone`).

Wake-all was a strict loss (Mac +25%, PC +12%, Deck neutral), so no switch
is kept.

### D2. APU batch always

`device_rounds(id, n)` sets the device's grant to n. `DeviceWait` takes one
(`grant--`); `DeviceDone` with grants left and the device present returns
without signalling done, and the thread takes the next at once. `worked`
is the OR of the passes. With a grant each, nothing ran between the frames
either (every guest thread is parked during a step, and the APU's interrupt
delivery is part of its pass), so guest state is the same: the spike's
hashes agreed on four hosts. A device that leaves mid-batch sets done and
grant as before, which ends the stepper's wait.

### D3. One-CPU placement: `det_affinity`, not `RECOMP_GUEST_CPUS`

Both were offered. `det_affinity` it is, because:

- `RECOMP_GUEST_CPUS` is a config key for stock play with a meaning of its
  own: the title's threads on one core "as on the console", with the
  device threads deliberately left off it (they stand in for interrupts,
  and on the guest core a DPC would queue behind a spinning main thread).
  Det mode is the opposite case: a device thread runs only while every
  guest thread is parked, so putting it on the same CPU costs nothing.
  Extending the key would give it two meanings by mode.
- Its default is unset = every core, and its `one` takes the lowest core
  (cpu 0). The det default must pin, and not on cpu 0.
- It feeds the priority model (`xbox_GuestPriorityOn` reads whether the
  pin held). Making det mode pin through it would change what
  `GetThreadPriority` answers in det runs, a guest-visible change the hash
  gate would have to absorb. `det_affinity` touches only host placement.

They still agree: with `det_affinity=auto` and `RECOMP_GUEST_CPUS` naming
a core, the ring goes on that core, so a player's choice holds for the
devices too.

An explicit `det_affinity` mask wins over `RECOMP_GUEST_CPUS`: the guest
threads are pinned to the guest core when their role is logged, then move
to the mask at their join.

`auto` picks `xbox_GuestDetCpuPick(process mask)`: one logical CPU, the
lowest from cpu 2 up, else from cpu 1 up; none for a one-CPU process.
cpu 0 takes the IRQ work on Linux; Windows numbers SMT siblings side by
side, so cpu 1 is core 0's second thread; Linux numbers them n and
n + cores, so on 4 cores or more (the Deck) cpu 2 is a core of its own.
A 2-core/4-thread Linux host gets cpu 0's sibling, which still leaves
cpu 0 to the IRQs; reading the topology was not worth it for that case.
One logical CPU, not a core's two siblings: in a Deck session 0x4 gave
26.5 flips/s against 25.4 for 0xC. The decision is `sched_decide`, a
function of the key values and the host's masks, so the ctest runs every
rule on made-up masks (`xbox_GuestDetTestSched`).

Pins happen at `xbox_GuestDetJoin` and at a device thread's first
`DeviceWait`/`DeviceWaitIdle`, once per host thread (`t_aff_done`). A
refusal is said once and the ring stays where it is.

Not on macOS (no thread affinity; the shim's `SetThreadAffinityMask`
returns 0) and not on Android, where cpu 2 may be a little core and
`thread_place` owns placement.

### D4. Spin: Windows only, never with a one-CPU pin

`det_spin=us` (0 = off) and `det_spinners=n`. A waiter drops the lock and
spins on its predicate word up to `det_spin` us, at most `det_spinners`
at once (the stepper waiting for a device always may), then retests
under the lock before it sleeps: a wake sent while it spun went to nobody
(the spike's lost wake, fixed in 74eab3e9). The words a spinner reads
unlocked (`s_turn`, a device's `grant` and `done`) are written with
atomic stores (`DET_SET`) under the lock, so TSan sees no race.

The key is ignored, with a note, on non-Windows builds and whenever the
ring or the guest threads are on one CPU: a spinner there holds the CPU
from the thread whose hand-off it waits for. With `det_affinity=auto` and
`det_spin` set, auto leaves the ring unpinned (spin chosen). The ctest
forces the spin path on any host through `xbox_GuestDetTestSpin`.

### D5. Config read once, at the decision

`sched_config()` runs under its own `INIT_ONCE` when `xbox_GuestDetOn`
decides the mode on, before any thread reads it as on, so a device thread
that sees the mode on finds `s_aff` set. The mode's first line says where
the ring runs and whether it spins.

### D6. Threads a ring thread starts are not pinned (review)

On Linux `pthread_create` copies the creator's CPU mask. The POSIX
`CreateThread` already resets a new thread to the process mask (as Win32
does), but the runtime's own `pthread_create` threads did not: the
netplay receive thread, LAN discovery, force feedback, the CPU
rasteriser's workers, the image writer and the GLES warmer. Started from a
pinned guest or device thread, each would have shared the ring's CPU.
They now call `xbox_HostThreadStart()` first (`host_thread.h`; a weak
symbol so a library linked alone still links). On the Deck during a
native session, the netplay receive thread (named `guest-main`, the name
it inherited from its creator) sits on `0-7` while the ring is on `2`.
The debug samplers and trace threads call it too. A library's threads
made lazily from a ring thread are not covered; on
the Deck every dxvk and WSI thread was on all CPUs during det runs.
Windows and Wine give a new thread the process mask, so the change is a
no-op there.

## Risks

- A host whose cpu 2 is busy with something else (an IRQ-heavy NIC, a
  game recorder) now hosts the whole ring. `det_affinity=off` or a mask is
  the escape hatch; sessions on the Deck are the main target.
- Pinning interacts with Windows priorities: the ring's threads share one
  CPU, but only one is runnable at a time, so priority decides nothing
  among them.

## Native Deck joiner in sessions (spike open item)

The spike saw a native Deck joiner in sessions at 26.5 flips/s and 3.0 GHz,
against 30-32 and 3.4 GHz in replays. Measured on the final build
(runs/det-sched; flips 3000-7000; per-CPU busy sampled from /proc/stat):

| run | flips/s | clock | cpu2 (the ring) busy | ring ms/flip | nv2a | apu |
|---|---|---|---|---|---|---|
| replay, per-poll hash (h1) | 23.3 | 3378 MHz | 89% | 15.3 | 10.3 | 5.1 |
| replay, no hash (u1) | 32.1 | 3399 MHz | 85% | 15.7 | 10.2 | 5.1 |
| session joiner (s3n) | 26.3 | 2893 MHz | 83% | 20.1 | 11.7 | 6.0 |

- Not thread placement: the netplay receive thread is on every CPU now
  (D6), and the session's speed did not move (26.5 at fdc9ac46 against
  26.5 in the spike).
- Not portable_fp, which sessions turn on: a replay with it ran 31.0
  flips/s at the same hash.
- Not the ring CPU's load: 83% in the session against 85% in the no-hash
  replay, yet the clock is 2.9 GHz against 3.4. amd-pstate-epp
  (balance_performance) clocks the session lower at the same load; the
  per-step costs scale with it (nv2a x1.15, apu x1.18 for a 1.17 clock
  ratio).
- The ring has ~2.5 ms a flip on top of the clock ratio: the session's
  per-poll work (pads over the network, the 1/30 RAM hash), which is
  guest-thread time.

The clock gap is outside this change; it is filed as a follow-up (what
amd-pstate reacts to in a session: Wi-Fi interrupts, the pacing's short
sleeps, EPP).
