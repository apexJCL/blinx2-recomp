## Why

The Android groundwork (blinx `openspec/changes/android-port`, merged as
toolkit `5e013580`, CLI `19e24ea`, blinx `3de68cc`) builds BLiNX 1 as an
APK, but only on an Apple-silicon Mac with a JDK from Homebrew and rustup
already in place: `pins.json` names the `mac_arm64` command-line tools,
`sdk.ndk_clang` hardcodes the `darwin-x86_64` prebuilt, the JDK fallback is
a Homebrew path, `setup --android` and `build android` refuse any other
host, and the APK step runs `zip` and the build-tools' shell scripts. The
wizard has no Android target at all.

Players will do this the way they do everything else: from the build
wizard, most often on a Windows PC, with none of the Android tools
installed. The user asked (2026-12-04) for exactly that path: the wizard
on a Windows PC with nothing Android on it, through to an APK and the
install on a phone over USB.

## What changes

- **Every desktop host builds the APK (CLI, toolkit).** `setup --android`
  and `build android` run on Windows x86_64 and Linux x86_64 as well as
  the Mac: per-host command-line tools (sha256-pinned), the NDK's host tag
  (`darwin-x86_64`, `windows-x86_64`, `linux-x86_64`), the per-host SDK
  root, `.exe`/`.bat` tool names, and the APK assembly with no host shell
  tools (the JDK's `java` and `jar` run d8, apksigner and the zip steps).
- **A pinned JDK when the host has none (CLI).** Temurin 21 per host,
  sha256-pinned, unpacked into the SDK root (`.xbr/jdk-<version>`); a JDK
  the player already has (17 to 27) is used first.
- **rustup when the host has none (CLI).** The pinned `rustup-init` per
  host into `CARGO_HOME`/`RUSTUP_HOME` (user space); on Windows the GNU
  host toolchain, which needs no Visual Studio. The DSP crate links with
  the NDK's `clang` given its `--target`, the same way on every host.
- **`package android` (CLI).** The one command the wizard runs for the
  target, as for every other: import, setup (including `--android`),
  generate, `build android`, and the signed APK copied into the output
  folder, with `--plan --json` for the wizard's pages. Google's SDK
  licence is accepted only by `--accept-android-sdk-license`.
- **`android devices --json` (CLI).** The attached devices and their
  states (`device`, `unauthorized`, `offline`, none), so the wizard can
  say what the player must do on the phone.
- **The wizard's Android target (wizard).** An "Android phone or tablet"
  card; the SDK licence as a required tick on Review when Android is
  built; Build runs `package android`; Done shows how to turn on USB
  debugging, looks for the phone (`android devices --json`), installs
  (`android install`) and copies the game files (`android push-files`),
  each with its progress in the log. The wizard keeps the Android tools in
  its build folder (`tools/android-sdk`, `tools/rustup`, `tools/cargo`)
  unless the player's environment names an SDK, so deleting the build
  folder removes them.
- **A headless developer run (wizard).** `--headless --target T --dump D`
  runs the same Prepare, doctor and build steps with no window, printing
  the log; `--install` adds the Android install steps. It is how the
  Windows PC test drives the wizard over ssh, and how CI can.

## Out of scope

- macOS on Intel, Windows on arm64, Linux on arm64 hosts (no pins).
- Wi-Fi debugging (`adb pair`): USB only for now.
- A release-signed APK or any distribution: the app stays self-built and
  debug-signed with the player's own key, as in android-port D7.
- OEM USB drivers on Windows: the steps name the fix; the wizard installs
  no driver.

## Impact

- CLI: `src/xboxrecomp_cli/android/{pins.json,sdk.py,dsp.py,setup.py,adb.py}`,
  a new `src/xboxrecomp_cli/package/android.py`, `build.py`, `setup.py`,
  `doctor.py`, `manifest.py` (`[wizard] targets` takes `android`),
  `docs/wizard.md`, tests.
- Toolkit: `cmake/android_app.cmake` (host-neutral tools).
- Wizard: `internal/{gamecfg,model,runner,screens,hostinfo}`, `cmd/wizard`.
- blinx: `game.toml` (`android` in `[build]`, `[package]` and `[wizard]`
  targets once the `[cli]` pin moves; until then the PC test sets it in
  its own clone), `docs/android.md`.
- Hosts: the Windows PC (native Windows 11, `D:\bench\android-wizard\`) for
  the first-time run; Linux is owed (task 6.3).
