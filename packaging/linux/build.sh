#!/bin/sh
# Build cat_recomp for Linux x86-64 on the Mac: clang and lld
# against the Steam Linux Runtime 3.0 (sniper) sysroot, design D4's route,
# since the amd64 SDK image took over 50 minutes under emulation. The
# binary needs glibc 2.29 at most, within sniper's 2.31.
#
#   SNIPER_SYSROOT  the sysroot from the toolkit's tools/linux/sysroot.sh
#   SNIPER_LLVM     clang and ld.lld (default: the pinned llvm-mingw)
#   XBOXRECOMP_DIR  the toolkit (default ../xboxrecomp)
#   DXVK_NATIVE     ON: the D3D11 backend over dxvk-native (the toolkit's
#                   XBOXRECOMP_DXVK_NATIVE); default OFF, the CPU path
#   VKD3D_SHADER_DIR  with DXVK_NATIVE=ON, the toolkit's tools/linux/vkd3d.sh
#                   output (default <toolkit>/build/vkd3d-sniper)
#
# The RUNPATH is $ORIGIN/lib, where a package puts the .so files it ships
# (dxvk-native, vkd3d-shader); CMake's build-tree default would name this
# Mac's paths in the binary.
set -eu
here=$(cd "$(dirname "$0")/../.." && pwd)
tk=${XBOXRECOMP_DIR:-$here/../xboxrecomp}
out=${1:-$here/build-linux}
llvm=${SNIPER_LLVM:-$(ls -d "$here"/third_party/llvm-mingw-*/bin 2>/dev/null | tail -1)}
: "${SNIPER_SYSROOT:?set SNIPER_SYSROOT (from the toolkit tools/linux/sysroot.sh)}"
cmake -S "$here" -B "$out" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DXBOXRECOMP_DIR="$tk" \
    -DCMAKE_TOOLCHAIN_FILE="$tk/tools/linux/sniper-clang.cmake" \
    -DSNIPER_SYSROOT="$SNIPER_SYSROOT" -DSNIPER_LLVM="$llvm" \
    -DXBOXRECOMP_DXVK_NATIVE="${DXVK_NATIVE:-OFF}" \
    -DXBOXRECOMP_VKD3D_SHADER_DIR="${VKD3D_SHADER_DIR:-$tk/build/vkd3d-sniper}" \
    -DCMAKE_BUILD_WITH_INSTALL_RPATH=ON -DCMAKE_INSTALL_RPATH='$ORIGIN/lib'
cmake --build "$out" -j "${JOBS:-8}"
