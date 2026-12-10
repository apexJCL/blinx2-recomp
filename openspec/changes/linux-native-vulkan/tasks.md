Conventions:
- **Branches.** One branch name per phase item, shared by its repos, each repo in its own worktree under `wt/<item>/`: the toolkit off `posix-host/portability`, the CLI off `main`, cat off `main`. Phase 1 is `ITEM/linux-p1` under `wt/ITEM/`; later phases follow the same pattern (for example `ITEM/linux-p2` under `wt/ITEM/`).
- **Builds** happen on the Mac only (design D4). The Deck runs binaries and never builds them, except the optional task 5.6 (design D10). Deck slots come from the orchestrator (`notes/benches.md`; `blinx2 bench` takes the flock).
- **No sound on the Mac.** Headless runs set `SDL_AUDIO_DRIVER=dummy`. Sound on the Deck is allowed.
- **Evidence:** `bench-logs/<stamp>`; raw dumps and probe outputs in `xbox-recomp/runs/linux-native/` (the spike's probes are in `xbox-recomp/runs/linux-vulkan/`). Nothing derived from the game is committed.
- **Tracker:** The tracker item (spike, accepted). One implementation item per phase, filed by the orchestrator.
- **Gates.** Each merge passes the CLAUDE.md gates that apply to it (table below), and every merge gets a review whose fixes go back to the branch agent.
  - **Mac:** build with `export DEVELOPER_DIR=/Library/Developer/CommandLineTools` and `-DXBOXRECOMP_ENHANCE=ON`; `tests/posix_ctest.sh <build-dir>` 0 FAIL.
  - **Linux:** the same ctests built on the Mac for Linux x86-64 and run on the Deck (later the PC under Linux), 0 FAIL (from 1.5 on).
  - **Goldens** whenever a change touches what the game executes (runtime, kernel, renderer, audio, input): the Metal golden on the Mac (`blinx2 golden`) and the D3D11 golden on **native Windows** (the PC booted into Windows; the user switches the boot). Native Windows is required. `blinx2 bench golden` under Proton is only a stop-gap when no Windows host is up, and the Windows run is then still owed (design D7).
  - **Native Linux golden** (from Phase 2): the D3D11 golden over dxvk-native, on the Deck until the Linux/Proton host PC is re-provisioned with Linux, then on the PC. It adds to the Windows gate; it never replaces it.
  - **cat:** `uv run pytest scripts`, `uv run ruff check . && uv run ruff format --check .`.
  - **CLI:** `uv run pytest tests` plus the same ruff checks; `wizard/check.sh` for wizard changes.

| Task | Mac build + ctest | Linux ctest (Deck, later PC) | Metal golden | Windows golden (native; Proton stop-gap) | Native Linux golden | cat pytest/ruff | CLI pytest/ruff |
|---|---|---|---|---|---|---|---|
| 1.1 root build fixes | yes | yes | if shared code changes | if shared code changes | no | no | no |
| 1.2-1.3 fault path (shared with arm64 macOS) | yes | yes | **yes** | **yes** | no | no | no |
| 1.4 file-layer case fallback (every host) | yes | yes | **yes** | **yes** | no | no | no |
| 1.5-1.8 sniper image, SDL3 check, CPU-path cat | yes | yes | no | no | no | yes (cat) | no |
| 2.x host seam | yes | yes | yes | **yes** (2.2, native Windows) | no | no | no |
| 3.x dxvk-native | yes | yes | no | yes | **yes** | no | no |
| 4.1-4.5 CLI | no | no | no | no | yes (4.5) | no | **yes** |
| 5.1-5.5 roll-out | no | no | yes | **yes** | **yes** | no | no |
| 5.6 optional Deck wizard test | none: it gates no merge | | | | | | |
| 4.6 cat targets and docs | no | no | no | no | no | **yes** | no |
| 4.7 wizard | no | no | no | no | no | no | **yes** + `wizard/check.sh` |

## 1. Phase 0: Linux host groundwork (may start early on a free worker; a prerequisite of the tracker item's merge)

- [x] 1.1 Build the toolkit root library on Linux x86-64. Probe B ran only the ctests, so this is the first full build. Fix any failures behind no new options. Mac and Windows builds stay unchanged.
- [x] 1.2 Add x86-64 Linux `sigaction` glue for trapped MMIO in the toolkit's POSIX fault path, using the existing x86-64 decoder in `mmio_decode.h` (`REG_RIP` and the `gregs` mapping). Add a ctest that traps a synthetic load and store. The arm64 macOS path shares this file, so the gate includes the Mac ctests, the Metal golden and the native Windows golden. Native Windows golden waived by the user (2026-10-21): the Windows codegen is identical (review, llvm-mingw disassembly); run at the next Windows boot.
- [x] 1.3 Turn the AC'97 and OHCI trap paths on for x86-64 Linux once 1.2 passes. Check that the AC'97 channel reset no longer spins (ctest).
- [x] 1.4 Add a case-insensitive fallback for guest file opens on case-sensitive file systems. It logs one warning per path. Add a ctest. It changes the kernel file layer on every host, so the gate includes the Metal and native Windows goldens. Native Windows golden waived by the user (2026-10-21): the Windows codegen is identical (review, llvm-mingw disassembly); run at the next Windows boot.
- [x] 1.5 Add the Steam Linux Runtime 3.0 (sniper) SDK builder image, pinned by digest, built through `docker build --output` with no bind mounts. It builds the toolkit and the ctests. Time a full build there (design D4).
- [x] 1.6 Check whether SDL3 (and which version) is in the sniper runtime. If not, build and bundle a pinned `libSDL3.so` (zlib). (Was 4.3.)
- [x] 1.7 Build cat for Linux x86-64 on the CPU path (`XBOXRECOMP_DXVK_NATIVE` OFF) in the sniper image. When the DSP is ON, link dsp56300's `x86_64-unknown-linux-gnu` archive and re-measure its cost on the Deck.
- [x] 1.8 SDL3 gate 8 under option (d) (`sdl3-migration` 10.2), on the Deck in desktop mode, Mac-built binaries only:
  - the POSIX ctests, 0 FAIL;
  - a 30 s windowed `@attract` (`RECOMP_WINDOW_QUIT_AFTER=30`) with sound, logging `SDL <driver> renderer` and `[SDL3] audio initialized: driver <pipewire|pulseaudio>`;
  - a `scripts/vpad.py` pad present at launch, and one created after launch (`host pad added`).

  Verify: logs in `bench-logs/`, a screenshot in `runs/linux-native/`.

  Passed on the Linux/Proton host on 2026-10-21 (`bench-logs/linux-native-gate8/`). The ELF links SDL2, so it logs `[SDL2] audio initialized`; the `[SDL3]` line waits.

## 2. Phase 1: D3D11 host seam (after the tracker item)

- [x] 2.1 Add `d3d11_host.h` and move every Win32 call in `nv2a_pb_d3d11.c` into `d3d11_host_win32.c`, with no behaviour change:
  - the window class and window (`RegisterClassA`, `CreateWindowW`, `GetModuleHandleA` :483);
  - sizing (`GetSystemMetrics`, `AdjustWindowRect` :501/:514, `SetWindowPos` :3791);
  - the title (`SetWindowTextW` :3909);
  - timing (`QueryPerformanceCounter`/`QueryPerformanceFrequency` :4132), which becomes a host clock call;
  - `wnd_proc` and the keyboard and mouse feed;
  - the swap-chain HWND and `MakeWindowAssociation`;
  - the `d3dcompiler_47` load.

  Done on toolkit `ITEM/linux-p1` in four commits (ce347f76, 2f911a5f, 342afe01, a11b091e), and the statics' rows in c6dbc282.
  - Upstream note (reassessment): the move takes about 400 lines out of `nv2a_pb_d3d11.c` into `d3d11_host_win32.c`, so upstream syncs of that file get harder. Upstream changes to its window, clock or compiler code now land in the host file by hand.
- [x] 2.2 Gate 2.1 with a Mac build and ctests, a Windows cross-build, and the D3D11 golden on native Windows (Proton only as a stop-gap, with the Windows run still owed). Every frame's verdict and flips/s must match main.

  Mac build and posix ctests pass (0 FAIL), and so does the Windows cross-build. The Deck Proton golden (GE-Proton11-7) passes attract, stage1 and story, each within 1% of main's flips/s. **Owed:** the native Windows golden, at the PC's next Windows boot.
  - The Metal golden was waived in review: the Metal path is untouched.
  - `d3d11_backend_smoke` (the standalone test of the moved code) ran under GE-Proton11-7 on the Deck at 394f1630, plain and with `RECOMP_D3D11_OCC=sync`. The device and swap chain come up, and visibility is 179/179 exact. The index-batch cases fail (rc 4: the last triangle and first rectangle read 0xFF603010). They fail on the base too (TASKS, 2026-11-05, c3d8ee52), and `main` returns at them. A diagnostic build that skips only `index_cases` passes every later case in both modes (rc 0). Logs are in `runs/ITEM-bench/deck/`.
- [x] 2.3 Add `d3d11_host_sdl.c`. It adopts the presenter's SDL3 window (as the Metal backend does) and passes the `SDL_Window*` as the `HWND`. It leaves input, title and window size to the SDL host layer, and reports the drawable size.

  Done in 8a371542 and 6fe1707e.
  - The presenter opens a Vulkan window in swap mode and lends it out through `fb_present_swap.h`. The events, title and fullscreen stay on its main-thread loop.
  - The backend reads the drawable size and queues resizes.
  - Gated by the `d3d11_host_sdl` ctest. It cannot run end to end before phase 2 links dxvk-native.
- [ ] 2.4 Draw the enhance-menu overlay through the SDL host on Linux, as the Metal presenter does. Visible behaviour matches Windows and macOS.

  **Code done; the on-screen check is owed (3.6).** In swap mode the backend draws the overlay in its own present, as on Windows. The SDL loop feeds it input and does not draw it.
- [x] 2.5 Add the HLSL compile shim over `vkd3d_shader_compile` (HLSL to DXBC TPF) in its own translation unit, with flags mapped from the backend's `D3DCompile` calls. Add a unit test that compiles every emitter's output for the attract frames' shader set.

  Done in ab700dfb with the `d3d11_hlsl_vkd3d` test.
  - The test covers the emitters, plus the 161 entries of a Deck Proton attract cache.
  - vkd3d-shader 1.18 compiled all 272 shaders. 1.14 (Fedora 42 and 43) fails 4 pixel shaders that use `[unroll]`, so phase 2 needs 1.18 or later.
  - 39 random vertex programs emit `-1.#INF`, which vkd3d rejects. No game shader does.
  - None of the 161 cached Proton shaders comes out byte-equal, under 1.14 or 1.18. The cache came from Proton's `d3dcompiler_47`; none of its entries is from vkd3d-shader natively. Task 3.4 turns this count into a check.

  The review fixes are in 8ec61cde and 394f1630.
  - The swap sizes are now one atomic word each.
  - A windowed start keeps the presenter's window size. Only `present.surface=internal` asks for a resize.
  - The fallbacks clear `s_swap_win` before they destroy the window.

## 3. Phase 2: dxvk-native build and parity

- [x] 3.1 Add the CMake option `XBOXRECOMP_DXVK_NATIVE`, **default OFF**, so the existing POSIX Linux build, the ctests and `install_deps.sh` stay as they are. The CLI's `linux` target turns it ON. When ON:
  - it uses `dxvk-d3d11` and `dxvk-dxgi` from the DXVK native release tarball, pinned by version and sha256;
  - `libvkd3d-shader` is built unmodified from a pinned upstream source tarball (version and sha256 in the pins). The package's source link points at that exact tarball.

  Done in toolkit 281fe44e (`cmake/dxvk_native.cmake`, `cmake/vkd3d_shader.cmake`).
  - dxvk-native 3.1.1 steamrt-sniper, the DXVK that GE-Proton11-7 carries.
  - vkd3d-shader 2.1, built in the sniper SDK image on the Mac by `tools/linux/vkd3d.sh` (`docker build --output`, no bind mounts). It writes a `SOURCE` file naming the tarball and its sha256, and configure checks that file.
- [x] 3.2 Make `RECOMP_PB_BACKEND=d3d11` select the backend on Linux. Defaults on Linux: `d3d11` when built with `XBOXRECOMP_DXVK_NATIVE` ON (the shipped package), `cpu` otherwise. Document this in `docs/env.md`.

  Done in toolkit 281fe44e (`src/platform/pb_backend.[ch]`, the `pb_backend` ctest) and cat e479a4ac (the env.md row).
- [x] 3.3 Build cat for Linux with `XBOXRECOMP_DXVK_NATIVE` ON in the sniper image.

  Built with the phase 0 cross-build instead (`packaging/linux/build.sh`: clang plus the sniper sysroot, on the Mac), with `DXVK_NATIVE=ON`; the orchestrator allowed this. Cat e479a4ac sets `RUNPATH=$ORIGIN/lib`, so the build tree's Mac paths stay out of the ELF. The CLI `linux` target (4.1) still has to switch to the image.
- [ ] 3.4 Dump the DXBC of every compiled shader on one Proton run and one native run of the attract scenario, and diff them. Explain or fix each difference.
  - The `d3d11_hlsl_vkd3d` byte-equal count (0 of 161 at phase 1, against Proton's `d3dcompiler_47` cache) becomes an assert: all equal when the Proton and native vkd3d-shader versions are pinned to the same release. Otherwise it checks a reasoned allow-list, one line per differing shader.

  **Diagnosed; the assert is still to do.** The attract caches of a GE-Proton11-7 run (exe 96530cb, `d3dcompiler_47` over vkd3d) and of a native run (vkd3d-shader 2.1) share 57 keys. None is byte-equal, although both RDEF creator strings read `vkd3d-shader 2.1`. A native recompile of the 60 native entries is byte-equal (vkd3d is deterministic).
  - 51 differ only in RDEF. The fields (buffers, variables, offsets, sizes, flags, defaults) match. Proton writes one type entry per variable, while native shares one entry per type (`float4`, `uint4`), so the chunk is shorter (684 against 816 bytes). The reflection a caller sees is the same.
  - 6 also differ in SHDR and STAT: 5 `vs_5_0` and 1 `ps_5_0`, all with flags `0x8000` (optimisation level 3), none with `-1.#INF`. Native has 12 to 17 more instructions each, with the same temp count.
  - Cause: Wine's bundled vkd3d in GE-Proton11-7 is not the 2.1 release tarball, even though it reports 2.1. The two never come from the same release, so the check takes the allow-list branch: 51 lines "RDEF type sharing" and 6 lines "vkd3d snapshot code generation".
  - The golden passes natively (3.5), so these differences do not change what the game draws.
  - **Left:** the allow-list assert in `d3d11_hlsl_vkd3d`. It needs a Proton cache as input, which is game-derived and stays on the Mac and the Linux/Proton host.
- [ ] 3.5 Run the D3D11 golden natively on Linux (the Deck, or the PC once re-provisioned) against `analysis/golden/golden.json` (all scenarios). Record verdicts and flips/s beside the native Windows run of the same build. DXVK-native-only workarounds are logged in TASKS.md.

  **Native golden passes** on the Linux/Proton host (RTX 2060), at toolkit 281fe44e plus cat e479a4ac (exe sha 9c08be8a). The runs are in `runs/ITEM-native/20261112-golden2/`.
  - The runs used headless gamescope (`gamescope --backend headless -W 1920 -H 1080 --`), as the Proton bench does, because the Linux/Proton host has no graphical login.
  - Verdicts:
    - attract-title CLOSE (mae 2.07), attract-cliff EXACT;
    - stage1-stick, stage1-enemies-objectives (mae 8.7, limit 16) and stage1-hud CLOSE;
    - story-tsedit, story-menu and story-hub CLOSE.
  - Pace checks are within ±10%.
  - Flips/s: attract 35.0 (2624 flips), stage1 33.1 (3478), story 49.2 (4920; the Proton run of exe 96530cb on the same host had 4752).
  - The log shows the Vulkan window lent to the D3D11 swap chain, `vkd3d-shader 2.1`, feature level 0xB000, and the occlusion settle reading an `ID3D11Fence`.
  - **Owed:** the native Windows golden of the same build, at the PC's next Windows boot.
  - No DXVK-native-only workaround in the game path. Two run-side notes:
    - gamescope drops `LD_LIBRARY_PATH`, so the libraries go in `lib/` beside the exe (the RUNPATH);
    - gamescope segfaults after "Primary child shut down!" (rc 139), but the game itself exits cleanly.
- [ ] 3.6 Close the phase 1 follow-ups (review):
  - **Exit races Present.** In swap mode, `exit(0)` on the main thread races the ack thread inside DXVK's Present. Fix it one of two ways:
    - a closing flag plus a drain inside present;
    - or run the exit hooks, then `_exit`.
  - **No black screen.** When the Vulkan window fails, or `RECOMP_HEADLESS` is set, a d3d11 run falls back to the cpu backend or fails loudly. Today the backend finds no window and the screen stays black.
  - **One backend choice.** The presenter parses `RECOMP_PB_BACKEND` itself. It must ask the backend selector instead, because D1 makes d3d11 the default in dxvk-native builds even with the variable unset.
  - **Blob layout check.** Add a `_Static_assert`/`offsetof` check of the `d3d11_host_sdl.c` ID3D10Blob against dxvk-native's real `d3dcommon.h`, in the dxvk-native build.
  - **Stats.** The presenter's stats line shows 0 flips and 0 presents in swap mode. It should count the backend's presents.
  - **On screen.** Check 2.3 (windowed, fullscreen, `present.surface=internal`, resize) and 2.4 (the enhance-menu overlay) on screen on Linux.

  Done in toolkit 281fe44e, except the on-screen check:
  - Exit: a work bracket on the host seam, `d3d11_host_work_begin/end`, around every d3d11 vtable callback, with the Present nested inside. Once the window is closing, the presenter waits for the callback in flight, or the ack thread parks at its next one. Then no upload, draw, Map, occlusion settle or Present is inside DXVK when `exit()` runs. Native runs exit through atexit.
    - Toolkit 281fe44e bracketed only the Present. The review found the gap after the 100 ms idle return, and toolkit 654e77a0 closes it.
  - Black screen: the `pb_backend` selector demotes d3d11 to cpu when SDL video is unavailable. Seen on the Linux/Proton host with no display: "[GPU] d3d11 backend has no window ... drawing with the CPU rasteriser instead".
  - One choice: the presenter, the executor, Metal and the menu all ask `pb_backend`.
  - Blob layout: `_Static_assert`s against dxvk-native's `d3dcommon.h`.
  - Stats: they count the backend's Presents, with 0 dropped in the golden runs.
  - **Left:** the on-screen check. Every run so far was headless gamescope, which needs a desktop session on the Linux/Proton host or the Deck.

## 4. Phase 3: CLI, package, licences and wizard

- [x] 4.1 CLI: add the `linux` build target (`BUILD_TARGETS`) using the 1.5 image with `XBOXRECOMP_DXVK_NATIVE=ON`, and a `doctor` check for Docker and the pinned image.

  Done on CLI branch `ITEM/linux-target`, by the 3.3 route rather than the image: clang and lld cross-build against the sniper sysroot, on the Mac or a Linux host. Docker runs only once, through `docker build --output`, to make the sysroot and vkd3d-shader 2.1 (`linux_sdk.py`). Then a build needs no container, and a game build takes about 30 s on the Mac.
  - `SNIPER_SYSROOT` and `XBOXRECOMP_VKD3D_SHADER_DIR` override the default locations.
  - `doctor` prints the sysroot, vkd3d and Docker lines. It blocks `linux` on Windows hosts, where no Docker builds the sysroot.
  - `build.linux_dir` defaults to `build-linux`; the package build uses `build-pkg-linux`.
- [x] 4.2 CLI: add the `linux` package target (`linux-x86_64`), a tar with:
  - the exe;
  - `lib/` holding DXVK, vkd3d-shader and SDL3 if 1.6 requires it;
  - `RPATH=$ORIGIN/lib`;
  - a launcher;
  - `NOTICE` and `LICENSES/`: DXVK's own licence files copied from its tarball, LGPL-2.1 for vkd3d-shader with the exact source link, and zlib for SDL3 if bundled.

  Done (`package/linux.py`; templates in `package/templates/linux/`). `blinx2 package linux` writes `BLiNX2-<version>-linux.tar` (3.4 GB with the game files).
  - `lib/` holds `libdxvk_d3d11.so.0`, `libdxvk_dxgi.so.0`, `libvkd3d-shader.so.1`, `libSDL3.so.0`, `libepoxy.so.0` and `libcrypto.so.1.1`. The cross-build links SDL3, libepoxy and libcrypto from the sniper sysroot, which the Deck's host does not carry.
  - The exe has `RUNPATH=$ORIGIN/lib`.
  - `launch.sh` sets `DXVK_WSI_DRIVER=SDL3` and reads `launch.env`. cat's `packaging/launch.env.default.linux` selects `RECOMP_PB_BACKEND=d3d11`.
  - `LICENSES/BUNDLED-LIBRARIES.md` lists each library with its version, licence and file. It gives vkd3d-shader's source tarball URL and sha256, and the licence texts sit beside it.
  - Checked on the Deck: every `DT_NEEDED` resolves to `lib/` or the host, and RADV VANGOGH creates the device.
- [x] 4.3 Licence checks:
  - CLI `credits.py` entries for DXVK, vkd3d-shader and SDL3 (if bundled);
  - a cat `NOTICE` section for the Linux package's LGPL vkd3d-shader;
  - a package test that runs `readelf -d` (and `ldd` in the sniper image) on every bundled `.so` and fails if any pulls in a GPL-only dependency.

  Done.
  - `credits.py` has DXVK and vkd3d entries, and the SDL, libepoxy and OpenSSL roles now name Linux. cat's `NOTICE` has a "The Linux build" section.
  - In place of `readelf` and `ldd`, which a Mac or Windows build host lacks, `package/elfcheck.py` reads each ELF's dynamic section with the stdlib. It runs on every package and refuses to ship if:
    - a `DT_NEEDED` name is in neither the host-library table nor `lib/`;
    - a library is GPL-only (no linking exception);
    - an RPATH or RUNPATH names a build-host path;
    - a library in `lib/` needs another library in `lib/` but has no `$ORIGIN` RUNPATH and is not also needed by the exe. libdxvk_d3d11 loads libdxvk_dxgi only because the exe needs it as well; the loader matches it by soname.
  - Tests: `tests/test_linux_package.py`.
- [ ] 4.4 CLI: add `package install` for `linux` on SteamOS, the default package there; `steamos` (Proton) becomes opt-in. It creates a non-Steam shortcut set to run under "Steam Linux Runtime 3.0 (sniper)" with `DXVK_WSI_DRIVER=SDL3`.
- [ ] 4.5 CLI: add a native mode to `bench` and `golden` (`--native`) that runs the Linux package on the Deck without umu.
- [x] 4.6 cat: add `linux` to `game.toml` `[build]` and `[package]` targets, and document it in the README and `docs/`.

  Done for BLiNX 2 (cat branch `ITEM/linux-target`). `[wizard] targets` is unchanged (4.7). The README platform table has a native (testing) row, and `docs/packaging.md` has a `linux` (testing) row and section 4b. The other games follow in their own items.
  - **Deck, native (2026-11-13; exe a080cd42, cat fdd80b25 plus the worktree, toolkit 15f6505e).** Run in the Game Mode session, `DISPLAY=:0`, with no Proton or umu. Runs are in `D:\bench\archive\ITEM-bench/20261113-133324/`.
  - attract: 2507 flips in 75 s (33.4/s; Deck Proton 32.5). The golden passes: attract-title CLOSE (mae 2.02, pace 59.9 against 58.3 fps), attract-cliff CLOSE (mae 0.18).
  - stage1 and story: **owed.** A Steam client update restarted the session during the series, and the Deck came back in Desktop Mode. stage1 died at flip 204. story found no video device and ran on the CPU rasteriser, which is the 3.6 fallback, as intended.
- [ ] 4.7 Wizard: offer the `linux` target on Linux hosts **that have Docker** (the Linux/Proton host and other desktop distros), using the same sniper image as the CLI. Test it on the PC under Linux once it is re-provisioned. The wizard on SteamOS (no Docker, which would need the clang plus sniper sysroot route) is not a gate. It gets one optional test in 5.6 (design D10).

## 5. Phase 4: gates and roll-out

- [ ] 5.1 Review of each merge (toolkit seam, Linux host, CLI). Fixes go back to the branch agent.
- [ ] 5.2 From Phase 2 on, every change that touches what the game executes runs the native Linux golden in addition to the native Windows and Metal goldens (design D7).
- [ ] 5.3 Hand the orchestrator the proposed CLAUDE.md "backends agree" wording (design D9) to apply. Do not edit CLAUDE.md from the branch.
- [ ] 5.4 Hand the orchestrator the gate changes for CLAUDE.md and `bench-coordination`: native Linux added as a gate, native Windows required, Proton a stop-gap; the re-provisioned PC takes over Linux and Proton runs from the Deck.
- [ ] 5.5 Update TASKS.md and RESUME.md. Record Linux arm64 and the SDL_GPU revisit conditions (design D3) as follow-ups.
- [ ] 5.6 **Optional, last, gates no merge** (design D10). One wizard build-and-test on the Deck as a low-resource host. The wizard builds the `linux` target on the Deck through the clang plus sniper sysroot route (SteamOS has no Docker) and the result is launched once.
  - The user granted a one-off exception to the no-builds-on-the-Deck rule for this test only (2026-10-21).
  - It runs only after 5.1-5.5 have merged, in an orchestrator Deck slot.
  - Record the build time, peak memory and disk use in TASKS.md. A failure becomes a TASKS follow-up, not a blocker.
