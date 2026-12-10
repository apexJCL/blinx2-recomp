## Context

android-port (blinx `openspec/changes/android-port`, D2, D3, D7, D10)
made `setup --android`, `build android` and the adb commands for one host:
an Apple-silicon Mac. What ties it to that host:

| Piece | Mac-only today |
|---|---|
| `pins.json` `cmdline_tools` | one URL, `commandlinetools-mac_arm64` |
| `sdk.ndk_clang` | `toolchains/llvm/prebuilt/darwin-x86_64` |
| `sdk.java_home` | Homebrew `openjdk@25` fallback; `/usr/libexec/java_home` |
| `sdk.adb_path`, `sdkmanager` | no `.exe` / `.bat` |
| `sdk.DEFAULT_ROOT` | `~/Library/Android/sdk` |
| `dsp.RUSTUP` | `~/.cargo/bin/rustup` only, never installed |
| `setup_sdk`, `build.check_build_target`, `doctor` | refuse or skip non-macOS |
| toolkit `android_app.cmake` | `zip`; `d8`/`apksigner` shell scripts; `:` classpath; `PATH=a:b` |
| wizard | no `android` target anywhere (`gamecfg.Targets`, `model.TargetLabels`) |

The Windows PC (native Windows 11, `ssh <bench-host>-win`) is the test host:
it has git, Python and uv installed system-wide but nothing Android, no
JDK and no Rust. The first-time run strips PATH to the system folders, so
the wizard fetches its own uv and MinGit as on a player's PC.

## Goals / non-goals

Goals: one `package android` that runs the whole first-time path on
macOS arm64, Windows x86_64 and Linux x86_64 in user space, driven by the
wizard; the install over USB from the wizard's Done page.

Non-goals: Intel Macs and arm64 Windows/Linux hosts; Wi-Fi adb; OEM USB
drivers; a release key or any distribution.

## D1. Host keys and per-host pins

One host key per supported host, the same words the wizard's `pins.json`
uses for its own downloads, in Python: `sdk.host_key()` →
`macos-arm64`, `windows-x86_64`, `linux-x86_64`; any other host raises
"setup --android supports macOS on Apple silicon, Windows x86_64 and Linux
x86_64". Per-host entries in `android/pins.json`:

- `cmdline_tools.hosts[<key>]`: 22.0 (build 15859902), the last release
  whose sdkmanager is Google's Java tool (Risks): url, sha256, sha1
  (Google's index), size. Google publishes sha1 only; each sha256 is the first download's,
  cross-checked with the index's sha1 (as android-port D2).
- `ndk_host_tag[<key>]`: `darwin-x86_64` (the NDK's universal binaries
  live there on Apple silicon too), `windows-x86_64`, `linux-x86_64`.
- `jdk.hosts[<key>]`: Temurin 21.0.13.1+2 (LTS) url, sha256 (Adoptium's
  API), size, and `home`, the path inside the archive to the JDK home
  (`Contents/Home` on macOS).
- `rustup.hosts[<key>]`: rustup-init 1.29.3 url, sha256, size, and the
  host triple: `x86_64-pc-windows-gnu` on Windows (D5).

Pins move by hand, reviewed, as `wizard/pins.json` does. Tests pin the
selection logic with fake host keys; no test downloads.

## D2. The SDK root and tool names per host

`sdk_root()`: `ANDROID_SDK_ROOT`, else `ANDROID_HOME`, else the host's
standard per-user place: `~/Library/Android/sdk` (macOS),
`%LOCALAPPDATA%\Android\Sdk` (Windows), `~/Android/Sdk` (Linux) — where
Android Studio puts it, so a player who has one shares it.

Tool names take the host's suffixes: `adb.exe`, `sdkmanager.bat`,
`aapt2.exe`, `zipalign.exe`, `java.exe`, `keytool.exe`. `ndk_clang` is
`<ndk>/toolchains/llvm/prebuilt/<tag>/bin/clang[.exe]`, the compiler
itself, never the per-API wrapper (`aarch64-linux-android30-clang` is a
shell script on POSIX and a `.cmd` on Windows); its target is passed as
`--target=aarch64-linux-android<min_sdk>` (D5).

Windows paths: every command is an argv list (no shell), so spaces in
the build folder are safe. CMake receives forward slashes for its `-D`
paths (`to_cmake_path`), as it writes them into Ninja files. Long paths:
the NDK's deepest file is about 150 characters below the SDK root; the
wizard's default SDK root, `<build folder>\tools\android-sdk`, keeps the
total under 260 for a build folder up to about 60 characters, and
`doctor` reports Windows' `LongPathsEnabled` when it is off and the root
is longer than that (a warning, not a refusal: sdkmanager and the JDK
handle long paths themselves; CMake and Ninja are the risk).

## D3. The JDK

Order: `JAVA_HOME`; the JDK of `java` on PATH (macOS: through
`/usr/libexec/java_home` when it is the stub, as today); the Homebrew
`openjdk@25` on macOS; the pinned JDK under `<sdk root>/.xbr/jdk-<ver>`.
The first that is a JDK (`bin/` holds java, javac, jar and keytool, with
`.exe` on Windows; a JRE is passed over) and whose `java -version` is 17
to 27 wins. When none is, `setup
--android` downloads the pinned Temurin 21 for the host (about 200 MB,
sha256 and size checked), unpacks it aside and moves it in, then uses it.
`build android` and the adb commands never download: they name the fix.

Why Temurin 21: an LTS inside the tested range, with one archive per host
and a sha256 published by Adoptium; the JDK only runs sdkmanager, javac,
d8, apksigner, keytool and `jar`.

## D4. The APK with no host shell tools (toolkit)

`android_app.cmake` keeps the android-port pipeline (D3 there) and swaps
each host-specific piece:

- `d8` and `apksigner` run as `java -Xmx2G -cp <bt>/lib/d8.jar
  com.android.tools.r8.D8` and `java -jar <bt>/lib/apksigner.jar`, what
  the build-tools' scripts do; no `.bat`, no `PATH` edit.
- `zip` becomes the JDK's `jar --update --no-manifest` (deflated
  `classes.dex`) and `jar --update --no-manifest --no-compress` (the
  stored libraries): checked on the Mac against the groundwork build, the
  entries, methods and CRCs match, and zipalign `-P 16` and apksigner
  verify pass. `find_program(zip)` goes.
- javac's classpath joins with `;` on a Windows host (`$<SEMICOLON>` in
  the custom command), `:` elsewhere.
- `aapt2`, `zipalign` and `javac` take `CMAKE_HOST_EXECUTABLE_SUFFIX`
  in their paths and in the existence check.

The APK's contents are the same on every host; its bytes are not (the
signing block's timestamps, deflate levels), so hosts are compared by the
entry list, CRCs and `aapt2 dump badging`, never by sha256.

## D5. rustup and the DSP crate

`dsp._rustup()`: `$CARGO_HOME/bin/rustup`, `~/.cargo/bin/rustup`, then
PATH. When none, `setup --android` downloads the pinned `rustup-init` and
runs `rustup-init -y --no-modify-path --profile minimal
--default-toolchain none --default-host <triple>` (it honours
`RUSTUP_HOME` and `CARGO_HOME`; nothing system-wide, no PATH change). On
Windows the triple is `x86_64-pc-windows-gnu`: its toolchain carries its
own MinGW linker for the crate's build scripts, so no Visual Studio is
needed. Then the pinned toolchain and the `aarch64-linux-android` target.
On Windows the toolchain is named with its host,
`1.99.1-x86_64-pc-windows-gnu`, for the install, the target and
`RUSTUP_TOOLCHAIN`: a player's own rustup whose default host is MSVC
would otherwise resolve the bare `1.99.1` to the MSVC toolchain, whose
build scripts need Visual Studio's linker.

The crate's linker and C compiler are the NDK's `clang` with
`--target=aarch64-linux-android<min_sdk>`: `CARGO_TARGET_<T>_LINKER=clang`,
`CARGO_TARGET_<T>_RUSTFLAGS=-C link-arg=--target=...`, `CC_<t>=clang`,
`CFLAGS_<t>=--target=...`, `AR_<t>=llvm-ar`. One way on every host.

A DSP failure stays a warning (android-port D8): the stub mix plays.

## D6. `package android`

The wizard runs one `package` per platform; Android joins as a target of
its own (`[package] targets` and `[wizard] targets` take `android`). It is
not a bundle like the others — there is nothing to install on this
computer and the game files travel over adb — so `package` hands it to
`package/android.py` right after the shared checks:

1. `--dump`: the import, as for every target.
2. setup: `setup_needs("android")` (cmake, ninja, tools Python, toolkit)
   plus `android_needs()` (SDK packages, SDL3, keystore, JDK). The run
   calls `run_setup` then `setup_android(accept)`. Without
   `--accept-android-sdk-license` a licence not yet accepted stops it
   with the licence's name (android-port D2).
3. generate, as for every target.
4. build: `build android` (`build-android/`).
5. package: the APK copied to `<out>/<app>-<version>-android.apk` (the
   version as the other bundles compute it), and `bundle: <path>` printed
   — the line the wizard's progress reads.

`--plan --json` gives the schema-1 plan the wizard reads: the stages
(import, setup, generate, build, package) with run or reuse, the version,
`output.kind` `full`, no bases, and the disk needs (D9). `--patch-from`,
`--hud-pack` and the texture flags are refused for android in plain words
(no installer to patch, the APK carries no pack yet).

## D7. `android devices --json`

`{"adb": path, "devices": [{"serial", "state", "model"}]}` from `adb
devices -l`, every state kept (`device`, `unauthorized`, `offline`,
`no permissions`). The wizard words each:

- none: turn on Developer options and USB debugging, plug the cable in,
  choose "File transfer" if the phone asks, and on Windows install the
  phone maker's USB driver if Windows does not find it;
- `unauthorized`: unlock the phone and tap Allow on "Allow USB
  debugging?";
- `offline`: unplug and plug in again;
- two or more `device`: the first is used, the list shows the serials
  (`--serial` passes the one picked).

`android install` and `android push-files` keep their android-port
behaviour: `install -r` (the app's files stay). `push-files` judges the
phone's files by content: after each push it leaves
`files/xbr-push.json` (every file's size and sha256, beside
`game_files/`, never in it) and the next push compares the local hashes
and the phone's listing with it. Nothing differs: skipped. Up to 64
files differ: those alone. Otherwise, or with no readable manifest, the
whole `<game_files>/.`, the local path in the host's form (adb accepts
`\` on Windows).

The adb server is shared by every adb on the computer, and a client of
another version kills and restarts it when it connects. With a server
already running (`host:version` asked over its socket, which changes
nothing), the adb that speaks its version is used, setup's or PATH's,
and none such is a refusal; that server is never stopped. A server a
command started itself is stopped (`adb kill-server`) when the command
ends, so no `adb.exe` keeps the build folder locked on Windows; the stop
is wrapped so it never hides the command's error. Between the start and
the stop another tool may attach to that server and loses it at the
stop, as on any `adb kill-server`. A command that started the server
lists the devices again (every 0.5 s, up to 5 s) while the list is empty
or a phone is connecting or authorizing, since a cold server's first
listing can miss a phone that is there.

The wizard keeps the server for its whole session: it passes
`--keep-server` to every android command (devices, install, push-files).
Stopping after Look for my phone would lose a one-time Allow before
Install. A `--keep-server` command that starts the server records its
address in `build-android/.xbr-adb-server`; `android stop-server` kills
only when that record names the current address, then deletes it, so
Android Studio's server is never stopped. The wizard runs stop-server
as it closes whenever the session ran an android command (headless: when
it ends), and once when getting ready finishes, for a crashed session's
leftover. Residual window: our server dies and another tool starts one
on the same address before the stop; the record then stops theirs.

The card's Look and Install run under a context the close cancels, with
the wizard holding their stdin, and are counted. A close while one runs
asks first, as a build does; then it cancels the command, waits for it
(a kill after 10 s), runs stop-server and closes the window, all off the
UI thread. A stop mid-push would otherwise let the push's next adb call
start a kept server nobody stops. The unauthorized advice says to tick
"Always allow from this computer".

push-files removes `files/xbr-push.json` before it pushes anything, so
the manifest exists only after a push that finished.

Behaviour change for adb users on every host, macOS included (noted in
docs/commands.md): a server these commands start is stopped after each
command (adb alone leaves it running); a running server that no
installed adb speaks to is refused rather than restarted; only
`tcp:HOST:PORT` in `ADB_SERVER_SOCKET` is read, so a server named any
other way (`localabstract:`, `vsock:`) is not seen and counts as not
running.

## D8. The wizard

- `gamecfg.Targets` and `model.TargetLabels` gain `android` ("Android
  phone or tablet (an app installed over USB)"), with a phone glyph and
  the sub-line "installed on your phone over USB after the build".
- doctor's `targets` lists `android` when `[package] targets` has it and
  the host is one of D1's; `blocked.android` otherwise. Its card is
  never this computer's own platform.
- Licence: when the run builds android, Review shows a required check,
  "I accept the Android SDK License Agreement", with its link
  (https://developer.android.com/studio/terms). Build waits for it; the
  tick is not saved, so each new build asks. It adds
  `--accept-android-sdk-license` to `package android` only.
- Tools folders: the children's environment gets
  `ANDROID_SDK_ROOT=<root>/tools/android-sdk`,
  `RUSTUP_HOME=<root>/tools/rustup`, `CARGO_HOME=<root>/tools/cargo`,
  unless the player's environment sets them (or `ANDROID_HOME`). The
  debug keystore stays at `~/.android/debug.keystore` (android-port D7):
  one key per user, so a rebuild in a new build folder still updates the
  app in place.
- Done, for an APK: the path, "Open folder", and an "Install on your
  phone" card: the USB-debugging steps (numbered, as the update steps
  are), "Look for my phone" (runs `android devices --json`, shows each
  device and what to do in its state), and "Install and copy the game"
  when one is ready: `android install --apk <apk>` then `android
  push-files`, their lines in the log pane, a spinner and the outcome
  line; a failure keeps the button for a retry.
- Disk: Android adds about 6 GB to the build folder's need (D9); the
  Welcome figure stays 15 GB, doctor's `disk_need` grows when Android is
  ticked.

## D9. Sizes and times

Measured on the Windows PC's first-time run (2026-12-04; Ryzen 7 3700X,
16 build jobs, 32 GB, wired line), headless wizard from `--source`, every
user folder on D:. Times are the run log's; sizes are on disk afterwards.

| Step | Download | On disk | Time (PC) |
|---|---|---|---|
| clone (bundle) + venv (cmake, ninja) | uv cache ~100 MB | venv 104 MB | 0:05 |
| import game files | (local) | 1.1 GB | 0:45 |
| JDK (Temurin 21) | 205 MB | 328 MB | 0:06 |
| cmdline-tools (24.0 then; the pin is now 22.0) | 148 MB (22.0: 156 MB) | 162 MB (22.0: 172 MB) | 0:06 |
| NDK, platform, build-tools, platform-tools | ~1.1 GB | 2.3 GB | 1:35 |
| Android CLI (the 24.0 shim's, in `~/.android`; gone with 22.0) | ~120 MB | 325 MB | (in the line above) |
| SDL3 for Android | 5 MB | 14 MB | 0:51 |
| rustup + toolchain + aarch64 target | ~300 MB | 1.2 GB | 0:35 |
| dsp56300 crate | 1 MB | 43 MB kept (work dir removed) | 1:12 |
| generate (parse, disasm, funcid, abi, hooks, recomp) | | gen 59 MB | 4:02 |
| build android | | 766 MB | 0:40 |
| APK | | 102 MB | 0:01 |
| **first time, total** | ~1.9 GB | ~6.6 GB | ~9:30 |
| again, nothing changed | | | 0:21 |

The review's rerun (fresh tools folder, cmdline-tools 22.0, a JRE in
`JAVA_HOME` and the player's own rustup with MSVC as default host) took
9:15 to the APK with the DSP on: the JRE was passed over and the pinned
JDK fetched, sdkmanager 22.0 answered its own licence prompt and fetched
no Android CLI (only its 3.5 MB repository cache in `~/.android/cache`),
and rustup installed `1.99.1-x86_64-pc-windows-gnu` alone.

The first PC run took 8:12 with the DSP off (the dlltool failure, D5);
its fix added the 1:12 crate build. The Mac's groundwork APK and the
PC's have the same 21 entries, methods, badging and classes.dex; libmain.so
and libSDL3.so differ by 0.1 to 0.2 % (another host's build paths).

## D10. The headless developer run

`wizard --headless --target T --dump D [--root R] [--out O]
[--source PATH#REF | --game DIR] [--accept-android-sdk-license]
[--install]`: no window. It runs `screens.Prepare` (uv, git, the clone),
`doctor --json`, `model.Steps` for the one target and the Android install
steps when asked, printing each line with the log pane's prefixes, and
exits non-zero on the first failure. Hidden from the usage text like the
other developer flags; docs/wizard.md lists it.

## Risks / trade-offs

- **sdkmanager on Windows** is a `.bat`; Python runs it through cmd, and
  an argument with `&` or `^` would be mangled. Every argument is ours
  (package names, `--sdk_root=` with the root): the root is checked to
  hold none of `&^%!` and refused in plain words otherwise.
- **The GNU Rust host** (found on the PC): windows-sys's raw-dylib
  imports make rustc run `dlltool.exe` from PATH for the host build
  scripts. rustup puts none there, and the toolchain's self-contained GNU
  dlltool needs an assembler it does not ship. cargo gets the NDK's
  `llvm-dlltool.exe`, copied as `dlltool.exe`, first on PATH.
- **sdkmanager is a shim from cmdline-tools 23.0** (found on the PC with
  24.0): it forwards to Google's "Android CLI", which it downloads
  unpinned ("latest") into `~/.android` (325 MB, outside the build
  folder) on first use, with usage metrics on, and it rejects
  `--no-metrics`. The pin is 22.0, the last release whose sdkmanager is
  the Java tool (checked in each release's `sdkmanager.bat`), with its
  own `--licenses`; a test keeps the pin below 23. When Google's index
  drops 22.0 or a pinned package needs a newer sdkmanager, the fallback
  is to call the CLI's own `android --sdk=<root> sdk install
  --no-metrics` with `ANDROID_USER_HOME` scoped under `tools/`, and
  Review says Google's CLI is fetched. The 24.0 shim's `.bat` read
  arguments with `%~1`, so `;` and `=` split them; arguments with a cmd
  separator stay quoted for any `.bat`.
- **The licence's refusal** names https://developer.android.com/studio/terms
  first (as the wizard's Review page links it), then sdkmanager's
  `--licenses`.
- **USB drivers on Windows**: many phones need the maker's driver for
  adb; the steps say so, the wizard does not install one.
- **A player's own SDK** (`ANDROID_SDK_ROOT` set) gets the pinned
  packages added next to theirs; nothing of theirs is removed.

## Test plan

- CLI unit tests: host key and selection (cmdline-tools, NDK tag, JDK,
  rustup per key), JDK search order with fakes, Windows names (`.exe`,
  `.bat`), `to_cmake_path`, the clang flags, `devices -l` parsing,
  `package android` plan rows and refusals.
- Wizard: `go test` for the target label and card, the licence gate, the
  env for the tools folders, the devices parsing and wording, the
  headless argument parsing; `wizard/check.sh`.
- Windows PC: the first-time run, headless wizard from a stripped PATH in
  `D:\bench\android-wizard\`, through the APK; `aapt2 dump badging`, the
  entry list against the Mac's groundwork APK.
- Mac: the CLI tests and a dry `setup --android` that changes nothing.
- Owed: a Linux x86_64 host run; the phone install on Windows (the user
  plugs the phone into the PC).
