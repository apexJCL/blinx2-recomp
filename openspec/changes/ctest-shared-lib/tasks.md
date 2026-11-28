# Tasks

- [x] Toolkit: `tests/CMakeLists.txt`, `tests/xr_test.cmake`, the guard in
      66 runtime-linking tests, 18 refusals through `xr_test_refuse`
      (feat/ctest-shared-lib 397e06c1)
- [x] `tests/posix_ctest.sh`: the `_shared` build, n/a from `refused.txt`,
      per-dir failures from the ninja log
- [x] Gates: POSIX ctests on the Mac: 164 pass, 4 skip, 18 n/a, 0 FAIL, the
      same verdict per dir as main's tree; `build/posix-ctest` 5.2 GB on
      main, 1.1 GB on the branch (`_shared` 462 MB); the suite in 2 min 28 s
- [x] A refusing test still refuses on its own (idex_channel on the Mac);
      the llvm-mingw cross configure of ac97_reset_posix (refuses),
      guest_cpu, idex_channel and the umbrella (8 POSIX-only refusals in
      refused.txt) passes
- [x] The rule: one ctest tree per toolkit checkout at `build/posix-ctest`
      is already in the workspace CLAUDE.md (2026-11-08); nothing to add
- [x] Review fixes (feat/ctest-shared-lib 197f8669): a test configured on
      its own that refuses through `xr_test_refuse` reads as n/a in
      `posix_ctest.sh` (idex_channel, kernel_events); `PAD_SESSION_TSAN` and
      `XBOX_FILE_HANDLES_ASAN` stop the umbrella configure (they need their
      own sanitized runtime); the rerun gives the same 164 / 4 / 18, 0 FAIL.
      A run on a non-git copy shows lf_attrs as a 5th skip (exit 77 when git
      ls-files fails), from the environment
