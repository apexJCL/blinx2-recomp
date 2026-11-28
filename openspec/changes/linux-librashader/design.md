# Design

## D1. Patch librashader instead of writing a Vulkan path

dxvk-native exposes the same D3D11 COM interfaces as Windows. The game
already hands librashader an `ID3D11DeviceContext` and a render target
view, so the Windows runtime works unchanged once it compiles on Linux.
A Vulkan runtime would need the game's Vulkan objects from inside DXVK,
which dxvk-native does not expose, and a second code path to keep in step.
The patch only widens `cfg` gates: no runtime logic changes, so presets
compile and draw the same as on Windows.

## D2. Vendored windows-rs crates with the gates opened

The `windows`, `windows-core` and `windows-strings` crates compile to
nothing off Windows. Their COM vtables and `HRESULT` plumbing are plain
Rust over the C ABI, and on x86-64 Linux the "system" ABI is the C ABI.
The patch adds copies of the exact registry versions under `linux-stubs/`
with the gates opened and three `std::os::windows` string conversions made
portable. `[patch.crates-io]` and `Cargo.lock` point at the copies.
`windows-future` (WinRT async, unused) becomes an empty crate. Each
librashader or windows-rs bump means redoing the patch:
`third_party/librashader/README.md` says how.

## D3. D3DCompile over vkd3d-shader

The runtime calls `D3DCompile` and `D3DCreateBlob` from d3dcompiler_47.
`d3dcompiler_vkd3d.c` implements only those two, with vkd3d-utils'
`D3DCompile2` options, and is linked into the .so. vkd3d-shader is the
compiler the game's own D3D11 backend uses on Linux, and the one Wine's
d3dcompiler_47 wraps under Proton, so presets compile to the same DXBC
natively as under Proton. The .so NEEDs `libvkd3d-shader.so.1` by soname,
and the bundle's `lib/` already holds it.

## D4. Prebuilt, pinned, built in sniper

Build machines have no Rust toolchain, so the toolkit fetches a pinned zip,
as for the Windows dll and the macOS dylib. `build-linux.sh` runs
`docker build --output` (or podman) on `Dockerfile.linux`: the sniper SDK
by digest, Rust 1.99.1 by sha256, cargo-about 0.9.3 and the source commit.
libstdc++ is linked statically with `--exclude-libs,ALL` and `-z defs`, so
the .so needs only glibc (2.31 or older), libgcc_s and vkd3d-shader. The
zip holds the .so, LICENSE.md, THIRDPARTY.txt (cargo-about and
`notices-linux.py`), SOURCE.txt and the patch. The patch is there because
MPL-2.0 asks for the source of modified files. CMake stages it as
`shaders/librashader-linux-d3d11.patch`. The zip is uploaded by hand to
the fork's release `librashader-v0.12.0-xbr1`; until then a build needs it
placed in `_deps/librashader/`.

## D5. elfcheck covers plugins

The bundle's licence and loader check (`package/elfcheck.py`) read only
the exe and `lib/`. A dlopened .so beside the exe is not NEEDED by
anything, so a bad one would have shipped unchecked. Every top-level
`*.so` now gets the library rules: each need is a host library or
reachable in `lib/`, there is no build-host RUNPATH, no `GLIBCXX_` or
`CXXABI_` need, and no `GLIBC_` version above 2.31 (from DT_VERNEED).

## D6. Missing library fails loudly

A failed download only warns at configure, and the game runs without the
library (present.shader says so, and the present stays stock). That is
right for a dev build, but a bundle whose README names `librashader.so`
must not ship without it. So on a dxvk-native build `librashader_linux_needs`
fails instead of skipping, and `package linux` with the enhancements layer
refuses.

## D7. Game Mode

The output-surface hold, which makes the swap chain the output's size
while a chain runs, relies on a Win32 popup. Under gamescope
(`present.surface=internal`) the SDL host draws the chain at the frame's
size, and gamescope scales the result, so a CRT mask can show moiré.
The docs say so and give the workaround. Porting the hold to
SDL is a follow-up.
