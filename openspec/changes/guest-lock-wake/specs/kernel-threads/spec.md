## MODIFIED Requirements

### Requirement: Guest priorities order the guest CPU
With the guest CPU lock on and `RECOMP_DEBUG=guest_sched=1`, the runtime SHALL keep each guest thread's base priority, normalised as NT does, and `KeQueryBasePriorityThread` SHALL return the stored value. A release of the guest CPU SHALL go to the highest-priority waiter that is not suspended, the oldest first among equals. A holder whose priority is above every waiter's SHALL keep the guest CPU at the quantum, at back edges, at spin-wait passes and at `NtYieldExecution`. A kernel call's soft release SHALL go to a lower-priority waiter only when the caller blocks (a wait only once it finds its object unsignalled) or after 2 ms. A waiter kept off the guest CPU for 4 s SHALL get one turn at the holder's next hand-off, reserved against other takers, and a logged line (a hang guard; a golden wants 0 firings). A hand-off, a blocking release or a priority change SHALL wake only the waiter that is to take the guest CPU, and a priority change, suspend or resume that does not change which waiter that is, or its priority, SHALL wake nobody. With the key off, the guest CPU SHALL behave as before.

#### Scenario: Time-critical lock
- **WHEN** a thread raises itself to priority 15 and others at normal priority wait for the guest CPU
- **THEN** the thread keeps the guest CPU across quanta and short kernel calls until it lowers its priority, and `KeQueryBasePriorityThread` returns 16 meanwhile

#### Scenario: Higher waiter
- **WHEN** a thread at a higher priority than the holder waits for the guest CPU
- **THEN** the holder gives way at its next back edge and the waiter runs before any equal or lower waiter

#### Scenario: Equal priorities
- **WHEN** every thread runs at the same priority
- **THEN** the guest CPU goes to waiters in arrival order and the holder gives way at the quantum, as with the key off

#### Scenario: Wait on a signalled object
- **WHEN** a time-critical thread waits on an object that is already signalled while a lower thread waits for the guest CPU
- **THEN** the wait returns without the lower thread running, as on the console

#### Scenario: A priority change that changes no turn
- **WHEN** the holder raises and lowers its own priority while other threads wait for the guest CPU
- **THEN** no waiter is woken, and the next hand-off wakes only the waiter that takes the guest CPU

#### Scenario: Key off
- **WHEN** `guest_sched` is unset
- **THEN** waiters are served in ticket order, each hand-off wakes only the next ticket's waiter, the priority query and set use the existing path, and CreateSuspended is ignored as before

## ADDED Requirements

### Requirement: Host placement of the guest threads on phones
On Android with the guest CPU lock on, the runtime SHALL place the guest threads and the APU frame thread on the host's big cores by default (sysfs `cpu_capacity`), with the APU frame thread on a big core of its own where the host has two, and left unplaced where it has one. Without the lock, the Android default SHALL stay the guest workers on the little cores. Desktop hosts SHALL place nothing by default. `RECOMP_DEBUG=thread_place` SHALL override the default, and `=none` SHALL place nothing. On hosts other than Windows the APU frame thread SHALL have its own thread name, `apu-frame`; on Windows it SHALL keep `mcpx.apu_thread` (the `audio` spec).

#### Scenario: AM on a two-big-core phone
- **WHEN** Auto Modellista (lock and `guest_sched` on) starts on the Moto Edge 20 Lite with no `thread_place`
- **THEN** the log shows the guest threads and `apu-frame` placed on the A76 cores, and the profile shows `apu-frame` apart from `guest-main`

#### Scenario: One prime core
- **WHEN** a game with the lock on starts on an Android SoC whose top `cpu_capacity` is one core
- **THEN** the guest threads are placed on that core and the log shows `thread_place apu-frame: fewer big cores here; unplaced`

#### Scenario: Windows keeps the APU thread's name
- **WHEN** the Windows build runs under Proton
- **THEN** the APU frame thread still shows as `mcpx.apu_thread` in the Linux task list, and the log has its `role=apu-frame` line
