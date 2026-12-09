#!/usr/bin/env bash
# gl4es: implements the desktop OpenGL 2.1 API on top of OpenGL ES 2.
# This is what lets Coin3D (desktop GL only) run on Android.
source "$(dirname "$0")/../scripts/env.sh"
src=$(fetch gl4es "$GL4ES_URL" "${GL4ES_SHA256:-}")
if stamp_ok gl4es "$GL4ES_VERSION"; then log "gl4es already installed, skipping"; exit 0; fi
log "Building gl4es for $ABI (API $API)"
bdir="$WORK_DIR/gl4es"
rm -rf "$bdir"
cmake -S "$src" -B "$bdir" "${CMAKE_ANDROID[@]}" -DNOX11=ON -DNOEGL=OFF -DSTATICLIB=OFF -DDEFAULT_ES=2
cmake --build "$bdir" -j "$JOBS" -- -k 0
# gl4es has no install target: copy the library and the desktop GL headers it provides.
lib=$(find "$src/lib" "$bdir" -name 'libGL*.so*' -type f | head -1)
[[ -n "$lib" ]] || { echo "gl4es library not found" >&2; exit 1; }
mkdir -p "$PREFIX/lib" "$PREFIX/include"
cp "$lib" "$PREFIX/lib/libGL.so"
# Android only loads unversioned sonames from an APK (libGL.so, not libGL.so.1).
patchelf --set-soname libGL.so "$PREFIX/lib/libGL.so"
cp -r "$src/include/GL" "$PREFIX/include/"
[[ -d "$src/include/KHR" ]] && cp -r "$src/include/KHR" "$PREFIX/include/"
stamp_set gl4es "$GL4ES_VERSION"
