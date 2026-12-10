Branches `android/wizard`: CLI off `main` `19e24ea`, toolkit off
`posix-host/portability` `5e013580`, blinx off `main` `3de68cc`, cat off
`main` `c18cce9e`. Worktrees `wt/android-wizard/{cat,xboxrecomp-cli,xboxrecomp,blinx}`.
The Windows PC work lives in `D:\bench\android-wizard\` only (never C:, never
`D:\bench\build-bench` or `build-matrix`); builds for this change run on the
PC, not the Mac. CLI commits use the public noreply identity for author and
committer, with no session trailer.

## 1. Spec

- [x] 1.1 proposal, design, tasks (this change)

## 2. CLI: every host (D1, D2, D3, D5)

- [x] 2.1 `pins.json`: per-host cmdline-tools, NDK host tags, Temurin 21,
  rustup-init (sha256 and size each)
- [x] 2.2 `sdk.py`: `host_key`, per-host SDK root, tool names, `ndk_clang`
  as the compiler with `--target`, `to_cmake_path`, JDK search order and
  the pinned JDK download; `setup_sdk` on every D1 host
- [x] 2.3 `dsp.py`: rustup found through `CARGO_HOME`, installed when
  missing, clang with `--target`
- [x] 2.4 `build.py`, `doctor.py`: no macOS-only gate for android; doctor's
  Android lines and the `android` target on every D1 host
- [x] 2.5 `setup --android --dry-run`: what it would fetch or build, nothing
  changed
- [x] 2.6 tests for 2.1–2.5

## 3. CLI: package android and devices (D6, D7)

- [x] 3.1 `package/android.py`: the run and `--plan --json`; refusals for
  the flags android has no use for
- [x] 3.2 `[package] targets` and `[wizard] targets` take `android`
- [x] 3.3 `android devices --json`
- [x] 3.4 tests; docs (`docs/wizard.md`, the android section)

## 4. Toolkit: the APK on any host (D4)

- [x] 4.1 `android_app.cmake`: java for d8 and apksigner, `jar` for the zip
  steps, the classpath separator, host suffixes
- [x] 4.2 the Mac groundwork intermediates assembled with `jar` match the
  zip-made APK (entries, methods, CRCs; zipalign and apksigner pass)

## 5. Wizard (D8, D10)

- [x] 5.1 `android` in gamecfg, model, the card, its glyph and words
- [x] 5.2 the licence tick on Review and `--accept-android-sdk-license`
- [x] 5.3 the tools folders in the children's environment
- [x] 5.4 Done: the install card (steps, Look for my phone, Install and
  copy the game)
- [x] 5.5 `--headless`
- [x] 5.6 `go test`, `wizard/check.sh`

## 6. Hosts

- [x] 6.1 Windows PC first-time run: stripped PATH, headless wizard from
  `--source`, `package android` through the APK; times and sizes into D9
- [x] 6.2 the APK checked: `aapt2 dump badging`, sha256, the entry list
  against the Mac's groundwork APK (`runs/android-wizard/`)
- [ ] 6.3 Linux x86_64 host run (owed)
- [x] 6.4 phone install from the PC through the Pi's adb server, tunnelled
  (the wizard's `--headless --install`: devices, `install -r`, push-files);
  owed: a phone plugged into the PC (Windows USB driver, the first Allow)
- [x] 6.5 Mac: CLI tests, `setup --android --dry-run` changes nothing
- [ ] 6.6 PC and Mac leftovers cleaned (listed in the branch report)
