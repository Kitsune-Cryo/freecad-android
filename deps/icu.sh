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
# Android itself ships libicuuc.so/libicui18n.so (another ICU version) and an app process may
# already have them loaded: the linker then reuses the system copy and FreeCAD fails with
# "cannot locate symbol _ZN6icu_76...". So our copies get their own names: libicuuc_fc.so, ...
for l in icudata icuuc icui18n icuio; do
  [[ -e lib$l.so ]] || continue
  real=$(readlink -f lib$l.so)
  cp "$real" "tmp-$l"
  rm -f lib$l.so lib$l.so.* lib${l}_fc.so
  mv "tmp-$l" lib${l}_fc.so
  patchelf --set-soname lib${l}_fc.so lib${l}_fc.so
done
for f in libicu*_fc.so; do
  for dep in $(patchelf --print-needed "$f" | grep -E '^libicu[a-z0-9]+\.so'); do
    base=${dep%%.so*}
    patchelf --replace-needed "$dep" "${base}_fc.so" "$f"
  done
done
ls -la libicu*_fc.so >&2; for f in libicu*_fc.so; do patchelf --print-needed "$f" >&2; done
stamp_set icu "$ICU_VERSION"
