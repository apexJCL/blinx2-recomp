# Buffered stdio on Windows, written once a flip

## Why

The tracker item found that with `RECOMP_FLIP_LOG=1` the four lines a flip
([PB-PERF], [GPU], [D3D11], [PACING]) cost the walker 1.5–1.85 ms a flip on
The Linux/Proton host (Proton, D3D11, stage1). The time is in NtWriteFile,
NtQueryInformationFile and NtSetInformationFile. `main.c` sets stdout and
stderr to `_IONBF`. The UCRT then writes an unbuffered stream one format
piece at a time: about 30 NtWriteFile for each log line. On the append-mode
log (`RECOMP_STDIO_LOG`) each write also takes a position query and a seek.
Under Wine each of these calls is a wineserver round trip (probe: 91
Nt calls a line). The cost is trace-only, but it inflates every Proton
bench's walk and decode.

## What changes

- **Toolkit, `recomp_stdio.{c,h}`** (in the `recomp_env` library, so every
  game links it). The toolkit owns the buffering policy:
  - `recomp_stdio_buffer()` replaces the games' two `setvbuf(_IONBF)`
    lines. On Windows a stream that is not a console gets a 64 KiB full
    buffer. A console stays unbuffered, and so does POSIX.
  - `recomp_stdio_flush()` writes the buffered streams. The walker calls it
    once a flip, after the flip log.
  - A backstop thread flushes after a second with no flush (the boot, a
    hang, no walker). A console control handler flushes on Ctrl+C or a
    close.
- **Flushes before every report that leaves stdio, and before every exit
  that skips the CRT:**
  - the [FATAL] filter and its abort handler (not after a stack overflow);
  - `recomp_exit_hook_run`, which every ExitProcess and TerminateProcess
    path of a window calls;
  - KeBugCheck, HalReturnToFirmware, HalInitiateShutdown;
  - the watchdog's `_exit`.
- **cat:** `host_stdio_setup` calls `recomp_stdio_buffer()`. The VEH's
  `crash_printf` flushes after each piece on Windows, so the [CRASH] report
  follows the held lines in order, and a second fault inside the report
  keeps what was already written.

## Not changed

- Stock output: the same lines, the same files. A console and POSIX hosts
  are unbuffered as before.
- No new env key.

## Trade-offs

- **A death no handler sees loses its last lines.** `__fastfail`, heap
  corruption and a stack overflow lose what is buffered. That is at most
  one flip's lines, or one second's while no flips come. Before, those lines
  were on disk.
- **A hard kill loses the tail.** A kill with no exit path (`taskkill /F`,
  wineserver kill) loses the same amount.
- **stdout and stderr interleave in chunks.** They are two buffers on one
  file, so within one flip their relative order is not kept. Within each
  stream the order is exact. Every per-flip line is on stderr.

## Other games

BLiNX 1, Burnout 3 and Auto Modellista keep their own copies of the stdio
setup, which have drifted. They get the per-flip and exit flushes from the
toolkit now, and these are no-ops while their streams stay `_IONBF`. Each
gets the buffering when its two `setvbuf` lines become
`recomp_stdio_buffer()`: a follow-up in TASKS.md. The redirect itself
(`RECOMP_STDIO_LOG`) stays in each game. It runs before anything prints, and
each game reports it in its own words.
