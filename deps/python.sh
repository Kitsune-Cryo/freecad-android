#!/usr/bin/env bash
# CPython for Android, built with CPython's own Android/android.py.
# android.py builds a native "build" Python, then the Android one, and fetches its
# prebuilt dependencies (OpenSSL, libffi, SQLite…). It installs the NDK version it wants via sdkmanager.
source "$(dirname "$0")/../scripts/env.sh"
: "${ANDROID_HOME:?set ANDROID_HOME to an Android SDK (android.py needs sdkmanager)}"

tag="${PYTHON_VERSION:-}"
if [[ -z "$tag" ]]; then
  tag=$(git ls-remote --tags --refs "$PYTHON_GIT" "v${PYTHON_SERIES}.*" \
        | grep -oE "v${PYTHON_SERIES//./\\.}\.[0-9]+$" | sort -V | tail -1)
fi
echo "note: CPython tag $tag" >&2
if stamp_ok python "$tag"; then log "python $tag already installed, skipping"; exit 0; fi

src=$(fetch_git python "$PYTHON_GIT" "$tag")
log "Building CPython $tag for $ABI"
host=aarch64-linux-android
( cd "$src"
  python3 Android/android.py configure-build
  python3 Android/android.py make-build
  python3 Android/android.py configure-host "$host"
  python3 Android/android.py make-host "$host" )

out="$src/cross-build/$host/prefix"
ls "$out" "$out/lib" >&2
ls "$out/lib" | grep -E "^libpython" >&2 || true
mkdir -p "$PREFIX/lib" "$PREFIX/include"
cp -a "$out"/lib/*.so "$PREFIX/lib/"
cp -a "$out/lib/python$PYTHON_SERIES" "$PREFIX/lib/"
cp -a "$out/include/python$PYTHON_SERIES" "$PREFIX/include/"
stamp_set python "$tag"
