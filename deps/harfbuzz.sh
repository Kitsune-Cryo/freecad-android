#!/usr/bin/env bash
# HarfBuzz text shaping, built the "amalgamated" way HarfBuzz documents: one translation unit
# (src/harfbuzz.cc), here with FreeType support. Avoids a Meson cross-file for one library.
source "$(dirname "$0")/../scripts/env.sh"
if stamp_ok harfbuzz "$HARFBUZZ_VERSION"; then log "harfbuzz $HARFBUZZ_VERSION already installed, skipping"; exit 0; fi
src=$(fetch harfbuzz "$HARFBUZZ_URL" "${HARFBUZZ_SHA256:-}")
log "Building HarfBuzz $HARFBUZZ_VERSION for $ABI"
TC="$ANDROID_NDK_ROOT/toolchains/llvm/prebuilt/linux-x86_64/bin"
"$TC/aarch64-linux-android$API-clang++" -std=c++17 -O2 -fPIC -shared \
  -DHAVE_FREETYPE=1 -I"$PREFIX/include/freetype2" \
  "$src/src/harfbuzz.cc" -L"$PREFIX/lib" -lfreetype -static-libstdc++ \
  -Wl,-soname,libharfbuzz.so -o "$PREFIX/lib/libharfbuzz.so"
mkdir -p "$PREFIX/include/harfbuzz"
cp "$src"/src/hb.h "$src"/src/hb-*.h "$PREFIX/include/harfbuzz/"
stamp_set harfbuzz "$HARFBUZZ_VERSION"
