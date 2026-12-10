# Design

## Where the cost was (probe)

The probe, `D:\bench\archive\ITEM-bench/stdio_probe.c`, prints the four flip-log
lines the way the game does: it freopens stdout and stderr in "a" mode on
one file and writes with fprintf(stderr). It ran under GE-Proton11-7 wine
on the Linux/Proton host with `WINEDEBUG=+file` for the counts, and with tracing off for
the timing.

| mode | Nt calls for 4 lines | µs a flip |
|---|---|---|
| `_IONBF` (stock) | 1211 NtWriteFile + 1210 NtSetInformationFile + 1210 NtQueryInformationFile over 10 flips: ~30 writes a line, each with a position query and a seek | 637 |
| `_IOFBF` + one fflush a flip | 1 NtWriteFile + 1 query + 1 seek a flip | 13 |

The UCRT writes an unbuffered stream one format piece at a time (a literal
run or one conversion). On an `_O_APPEND` descriptor each write first moves
the position to the end, which is the query and the seek.

## Choices

- **Buffer only on Windows.** On POSIX the games' SIGSEGV report and the
  [FATAL] line write fd 2 with write(2) from a signal handler. A handler
  cannot flush stdio safely, so a buffer would put the last lines after the
  report or lose them. A native write(2) costs about a microsecond, so
  nothing is gained there.
- **Not on a console:** an interactive console stays live, as before.
  `_isatty` is also true of NUL. A GUI-subsystem exe with no redirect has
  no descriptor (-2), so it gets no buffer either.
- **The flush a flip is in the walker's flip path**, after the flip log,
  inside the F_LOG cost stage (`nv2a_pb_cost`). A run with the flip log off
  pays one fflush a flip of whatever other lines came since. That is
  usually an empty buffer, and an empty fflush makes no system call.
- **The backstop thread** runs only when a stream is buffered. It wakes
  every 250 ms and flushes only after 1 s with no flush. While flips come,
  it never takes the streams' locks.
- **The flush before [FATAL] is skipped after a stack overflow**
  (0xC00000FD). The few KB of stack left would not carry the CRT's text-mode
  write, and the [FATAL] line itself matters more.
- **The exit hook flushes** with plain fflush(stdout) and fflush(stderr),
  not through recomp_stdio. The standalone tests that link
  `recomp_exit_hook.c` then need no extra source, and on an unbuffered
  stream an fflush does nothing.
- **Two appenders on one file.** With RECOMP_STDIO_LOG, stdout and stderr
  are two append-mode descriptors on the same file. Under Wine an append is
  a position query, a seek and a write, which is not atomic, so two threads
  writing at once can overwrite each other's bytes. That was already true
  of the unbuffered pieces. Buffering makes it rarer (one write a flip per
  stream, both flushed in turn by one thread) but does not remove it.
- **The ctrl-event window.** The console control handler flushes when the
  event arrives. Lines printed after that flush are written by the CRT's
  own flush in ExitProcess, unless the process is killed first, which loses
  them: the 5 s limit on a close event, or a SIGKILL after the bench's
  SIGINT.
- **Stack overflow and the watchdog flush through the backstop thread**
  (`recomp_stdio_flush_from_backstop`). They kick its event and wait up to
  250 ms for the reply. An overflowed stack cannot carry the CRT's write,
  and the watchdog's wedged thread may hold a stream's lock; the bounded
  wait still lets [FATAL] and `_exit(3)` come. A death on the thread that
  is inside the flush skips the flush (`recomp_stdio_flushing_here`).
- **Not covered: `__fastfail`.** The CRT's invalid-parameter and
  stack-cookie fastfail and heap corruption call no filter, so they lose the
  held lines (at most a flip, or a second with no flips). No
  invalid-parameter handler is installed, because that would change stock
  behaviour.

## Results (the Linux/Proton host, GE-Proton11-7, D3D11 stage1, 2026-11-12)

`blinx2 bench pacing --scen stage1 --runs 2`, A = `RECOMP_FLIP_LOG=1`, B = A
plus the host_prof sampler (58-72 s, `prof_dur=14`). [PB-PERF] means over
flips 2034-2453 (420 flips a run), ms a flip. Base is cat bbb60afd and
toolkit 4c6cbbcc (exe 7604b9853100); new is this change (exe 51cea09cbf37).
Both are built on the Linux/Proton host with `-gcodeview -gline-tables-only`.

| arm | runs | walk | decode | draw | settle |
|---|---|---|---|---|---|
| base | 210224, 210412, 210600, 210748 | 13.74-16.10 (mean 14.98) | 4.86-5.46 (mean 5.19) | 4.56 | 4.55 |
| new | 205259, 205447, 205635, 205824 | 12.02-13.46 (mean 12.90) | 3.99-4.35 (mean 4.16) | 4.53 | 4.18 |

- Decode falls 1.03 ms and walk falls 2.08 ms a flip. Walk minus settle
  falls 1.72 ms, because settle varies from run to run.
- On the walker thread, the profile's stdio Nt time (NtQueryInformationFile,
  NtWriteFile and NtSetInformationFile) falls from 2.02 to 0.01 ms a flip.
- Pacing is the same in both arms: 30.00 flips/s, p95 33.44-33.45 ms.

The forced crash used a temporary line, built on the Linux/Proton host only. At flip 600
it printed a marker into the buffer and wrote to a non-canonical address
before the flip's flush. The log (bench-logs/20261112-211035) has the flip
600 lines and the marker, then [CRASH] with the symbolized native stack,
then [FATAL]. The buffered lines go out ahead of the report.

After the review fixes, the forced crash was rerun with a marker on stdout as
well as on stderr, in two variants (`notes/ITEM/crash.sh av|so`):

- An access violation (bench-logs/20261112-213006): the stdout marker,
  then the flip 600 lines and the stderr marker, then [CRASH], then [FATAL].
- A stack overflow (alloca in a loop, bench-logs/20261112-213041): both
  markers, then [FATAL] 0xC00000FD. The backstop thread wrote the held lines.
  Under Wine the process then kept running until the bench's timeout. That
  happens after the filter has returned, so it is not the bounded wait.
