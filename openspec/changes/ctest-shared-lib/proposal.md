# One ctest tree per checkout, over one runtime build

## Why

`tests/posix_ctest.sh` configures every test project under `tests/` on its
own. About 60 of them link the whole runtime with
`add_subdirectory(../.. runtime)`, so each one builds its own copy of it
(about 75 MB). A tree was 5.2 GB, and the workspace held 38 GB of them,
one per agent worktree and review (report, section 3.3). Every
copy is also a full runtime compile.

## What changes

- **Toolkit:** `tests/CMakeLists.txt`, a new umbrella project, adds the
  runtime once and then each runtime-linking test as a subdirectory. Each
  such test now adds the runtime under `if(NOT TARGET xboxrecomp)`, so it
  still builds on its own (Proton list, Windows, a developer's
  `cmake -S tests/<name>`). `posix_ctest.sh` builds those dirs in
  `BUILD_DIR/_shared` and the rest as before. Output, verdicts and the
  one-line-per-dir check are unchanged.
- **Refusals:** a harness that cannot run on this host (Windows-only, or
  POSIX-only on Windows) calls `xr_test_refuse("...")` and `return()`
  (`tests/xr_test.cmake`). On its own that is the same configure error as
  before; inside the umbrella it is recorded in `_shared/refused.txt`, and
  the script reports it as n/a, so one refusal does not stop the others.
- **Stay standalone:** projects that set runtime options before adding it
  (`kernel_language`, `template_main` and its variants) and the sanitizer
  variants (`pad_session_tsan`, `input_actions_tsan`).
- **The rule:** one ctest tree per toolkit checkout, at
  `build/posix-ctest` in the checkout under test, reused across runs and
  removed with its worktree (CLAUDE.md, 2026-11-08).

No runtime, game or generated code changes; no goldens.
