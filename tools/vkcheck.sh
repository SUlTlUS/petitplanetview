#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
source tools/egl-env.sh
mkdir -p build
flags=()
if [[ -n "${NDK:-}" ]]; then
    flags+=(-idirafter "$NDK/toolchains/llvm/prebuilt/linux-x86_64/sysroot/usr/include")
fi
if [[ -n "${TOOLS:-}" && -f "$TOOLS/gles/usr/lib/x86_64-linux-gnu/libGLESv2.so.2" ]]; then
    flags+=(-L"$TOOLS/gles/usr/lib/x86_64-linux-gnu")
fi
"${CXX:-g++}" -std=c++17 -O1 -Ivendor -Iapp/src/main/cpp "${flags[@]}" tools/vkcheck.cpp -o build/vkcheck.tmp -l:libvulkan.so.1 -l:libGLESv2.so.2
mv build/vkcheck.tmp build/vkcheck
