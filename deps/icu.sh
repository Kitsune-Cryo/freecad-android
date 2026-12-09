#!/usr/bin/env bash
# ICU (uc, i18n, data) for Android. ICU cross-compiles in two passes: a host build (its data tools
# run during the build), then the Android build pointing at it with --with-cross-build.
# ICU names its libraries libicuuc.so.76; Android only loads unversioned names, so they are renamed.
source "$(dirname "$0")/../scripts/env.sh"
if stamp_ok icu "$ICU_VERSION"; then log "icu $ICU_VERSION already installed, skipping"; exit 0; fi
src=$(fetch icu "$ICU_URL" "${ICU_SHA256:-}")
s="$src/icu4c/source"
log "Building ICU $ICU_VERSION (host pass, then $ABI)"

host="$WORK_DIR/icu-host"
rm -rf "$host" && mkdir -p "$host"
( cd "$host" && "$s/configure" --disable-tests --disable-samples --disable-extras >/dev/null && make -j "$JOBS" >/dev/null )

TC="$ANDROID_NDK_ROOT/toolchains/llvm/prebuilt/linux-x86_64/bin"
tgt="$WORK_DIR/icu-android"
rm -rf "$tgt" && mkdir -p "$tgt"
( cd "$tgt" && \
  CC="$TC/aarch64-linux-android$API-clang" CXX="$TC/aarch64-linux-android$API-clang++" \
  AR="$TC/llvm-ar" RANLIB="$TC/llvm-ranlib" \
  CFLAGS="-O2 -fPIC" CXXFLAGS="-O2 -fPIC -std=c++17" LDFLAGS="-static-libstdc++" \
  "$s/configure" --host=aarch64-linux-android --with-cross-build="$host" --prefix="$PREFIX" \
     --disable-tests --disable-samples --disable-extras --disable-tools --enable-shared --disable-static \
     --with-data-packaging=library && \
  make -j "$JOBS" && make install )

# Unversioned sonames and dependencies (libicuuc.so.76 -> libicuuc.so).
cd "$PREFIX/lib"
for l in icudata icuuc icui18n icuio; do
  real=$(ls lib$l.so.*.* 2>/dev/null | head -1) || true
  [[ -n "$real" ]] || continue
  rm -f lib$l.so lib$l.so.[0-9]*[!.]* 2>/dev/null || true
  mv "$real" lib$l.so
  rm -f lib$l.so.*
  patchelf --set-soname lib$l.so lib$l.so
done
for f in libicu*.so; do
  for dep in $(patchelf --print-needed "$f" | grep -E '^libicu[a-z0-9]+\.so\.'); do
    patchelf --replace-needed "$dep" "${dep%%.so.*}.so" "$f"
  done
done
ls -la libicu*.so >&2
stamp_set icu "$ICU_VERSION"
