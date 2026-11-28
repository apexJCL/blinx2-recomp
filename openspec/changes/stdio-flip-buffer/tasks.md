# Tasks

- [x] Probe: Nt calls and µs a flip for the flip log, `_IONBF` against
      `_IOFBF` with one fflush a flip (Proton wine, the Linux/Proton host).
- [x] Toolkit `recomp_stdio.{c,h}`: the policy, the buffer, the flush a flip,
      the backstop thread and the console control handler.
- [x] Flush in the walker's flip path, the exit hook, the [FATAL] filter and
      abort, KeBugCheck, HalReturnToFirmware, HalInitiateShutdown and the
      watchdog.
- [x] ctest `recomp_stdio_test`: the policy, a buffered stream held until the
      flush, an unbuffered one untouched.
- [x] cat: `recomp_stdio_buffer()` in `host_stdio_setup`; `crash_printf`
      flushes each piece on Windows.
- [x] Proton A/B on the Linux/Proton host, D3D11 stage1, flip log on: [PB-PERF] decode and
      walk, base exe against new.
- [x] A forced crash under Proton still writes its lines to the log.
- [x] Gates: Mac build, POSIX ctests, cat pytest and ruff, the Linux/Proton host D3D11
      golden.
- [x] Follow-up (TASKS.md): BLiNX 1, Burnout 3 and Auto Modellista swap
      their `setvbuf(_IONBF)` lines for `recomp_stdio_buffer()`.
