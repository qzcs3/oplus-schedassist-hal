#!/usr/bin/env bash
# Build libSchedAssistExtImpl.so (A52s clean-room SchedAssistExt impl) with NDK 27.
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/.." && pwd)"
NDK="${NDK:-/home/spize/dev/Android/Sdk/ndk/27.0.12077973}"
CXX="$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android30-clang++"
SYSROOT="$NDK/toolchains/llvm/prebuilt/linux-x86_64/sysroot"
ROM_TREE="${ROM_TREE:-$ROOT/../../target}"
UTILS_INC="$ROM_TREE/system/system/include"
mkdir -p "$ROOT/standalone/dist"

"$CXX" --target=aarch64-linux-android30 -std=c++20 -fPIC -shared \
    -I"$ROOT/include" \
    --sysroot="$SYSROOT" \
    -Wl,-soname,libSchedAssistExtImpl.so \
    -O2 -Wall -Wextra -Werror \
    "$ROOT/src/SchedAssistExtImpl.cpp" \
    -static-libstdc++ -ldl \
    -o "$ROOT/standalone/dist/libSchedAssistExtImpl.so"

echo "built $ROOT/standalone/dist/libSchedAssistExtImpl.so"
ls -lh "$ROOT/standalone/dist/libSchedAssistExtImpl.so"
