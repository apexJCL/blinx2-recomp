# Present shaders on native Linux (librashader.so over dxvk-native)

## Why

The native Linux build (CLI target `linux`) draws through
dxvk-native's Direct3D 11. The Windows build runs present.shader's presets
through librashader's D3D11 runtime, but the Linux bundle shipped no
library, so the menu's Shaders page did nothing there. The user asked for
it to behave as on D3D11 (2026-11-13). Upstream librashader
builds its D3D11 runtime on Windows only. Its Linux library has only the
OpenGL and Vulkan runtimes, and neither can draw into dxvk-native's D3D11
swap chain.

## What changes

- **Toolkit: one runtime, two hosts.** On a `XBOXRECOMP_DXVK_NATIVE` build,
  `nv2a_pb_d3d11.c` uses the same librashader D3D11 chain as on Windows.
  `nv2a_present_chain.c` already loads `<exe dir>/librashader.so`. The
  output-surface hold (the popup) stays Win32-only.
- **A prebuilt, patched `librashader.so`.** `third_party/librashader/
  build-linux.sh` builds librashader 0.12.0 (commit 87e8a97) with
  `linux-d3d11.patch` in the pinned Steam Linux Runtime sniper SDK image.
  The result is zipped as `librashader-x86_64-linux-d3d11-v0.12.0-xbr1.zip`
  for the toolkit fork's release `librashader-v0.12.0-xbr1`.
  `cmake/librashader.cmake` pins the zip by sha256, like the Windows dll.
- **The windows-rs gate patch.** It widens the runtime's
  `target_os = "windows"` gates to Linux. It also builds vendored copies of
  `windows`, `windows-core` and `windows-strings` (0.62.2 / 0.5.1) with
  their `cfg(windows)` gates opened, plus an empty `windows-future`.
- **The d3dcompiler shim.** `d3dcompiler_vkd3d.c` defines `D3DCompile` and
  `D3DCreateBlob` over `libvkd3d-shader.so.1`, the compiler the bundle
  already ships in `lib/`.
- **CLI.** The `linux` target stages `librashader.so` beside the exe, with
  `shaders/` and the MPL-2.0 licence. elfcheck applies its library rules to
  the plugins beside the exe as well (`librashader.so` is dlopened, never
  NEEDED) and reads `GLIBC_*` symbol versions against sniper's 2.31.
  A bundle with the enhancements layer refuses to package without the .so.
- **Docs** in both games: shaders work as on Windows, with the Game Mode
  caveat; the keyboard default is the same as on Windows.

Not in scope: the output-surface popup on SDL hosts (a follow-up of
The tracker item), and the keyboard default itself. BLiNX 2 enables the keyboard
in its `config.default.toml` on every platform; BLiNX 1 does not.
