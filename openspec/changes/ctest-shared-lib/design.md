# Design

## D1. One build of the runtime, not a prebuilt library

Two ways to share the runtime: export a prebuilt `libxboxrecomp` and import
it in each test project, or build the tests inside one CMake project. The
runtime's targets carry many usage requirements (include dirs, SDL3, Metal
frameworks, the dsp56300 archive, the enhancements switch); exporting them
from a build tree means `export()` over every target and a find step per
test. The umbrella needs none of that: CMake already handles a project that
adds the runtime as a subdirectory, which is how every game consumes it.
The only change to a test is the `if(NOT TARGET xboxrecomp)` guard.

## D2. Membership is the guard

`posix_ctest.sh` puts a dir in the shared build when its CMakeLists has the
guard line; `tests/CMakeLists.txt` takes the list from the script, or globs
for the same line when run by hand. A test that must configure the runtime
its own way keeps the unguarded add, which keeps it out.

## D3. Refusals inside one configure

`message(FATAL_ERROR)` stops the whole umbrella configure. The refusal
moves into `xr_test_refuse`, which raises the same error standalone and only
records the dir and message (two global properties, since a message may hold
a semicolon) under `XR_TEST_SHARED_RUNTIME`. The caller's `return()` ends
that directory. The umbrella writes `refused.txt`; the script prints n/a with
the message, as before.

## D4. Failures stay per dir

The shared build runs with `-k 0`. Ninja names each failed output by its
path, whose first component is the test dir (or `runtime`). A failure in one
test fails that dir; a runtime failure, or a build without ninja, fails every
shared dir, as a broken runtime did before (each copy failed the same way).

## D5. Sizes

Before: 68 runtime-linking builds, 4.8 GB of a 5.2 GB tree. After: one
runtime, the test executables (each still links the runtime statically,
5 to 7 MB), and the standalone projects. Measured numbers are in tasks.md.
