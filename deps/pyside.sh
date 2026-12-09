#!/usr/bin/env bash
# PySide6 + Shiboken6 for Android, from the official Qt for Python wheels (no build needed).
# Unpacked into $PREFIX/site-packages; the apps pick the Qt modules they need from there.
source "$(dirname "$0")/../scripts/env.sh"
if stamp_ok pyside "$PYSIDE_VERSION"; then log "pyside $PYSIDE_VERSION already installed, skipping"; exit 0; fi
log "Fetching PySide6 / Shiboken6 $PYSIDE_VERSION Android wheels"
dst="$PREFIX/site-packages"
rm -rf "$dst" && mkdir -p "$dst"
for url in "$SHIBOKEN_URL" "$PYSIDE_URL"; do
  f="$SRC_DIR/$(basename "$url")"
  [[ -f "$f" ]] || curl -fL --retry 3 -o "$f" "$url"
  python3 -c "import zipfile,sys; zipfile.ZipFile(sys.argv[1]).extractall(sys.argv[2])" "$f" "$dst"
done

# Report what the wheels contain and what their native code links to.
R="$ANDROID_NDK_ROOT/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-readelf"
echo "--- wheel layout" >&2
find "$dst" -maxdepth 2 | sort | head -80 >&2
du -sh "$dst"/* "$dst"/PySide6/{Qt,lib,jar,include,support} >&2 || true
find "$dst/PySide6/Qt" "$dst/PySide6/lib" -maxdepth 2 | head -20 >&2 || true
for so in "$dst"/shiboken6/*.so "$dst"/PySide6/libpyside6*.so "$dst"/PySide6/QtCore*.so "$dst"/PySide6/QtWidgets*.so; do
  [[ -f "$so" ]] || continue
  echo "--- $(basename "$so")" >&2
  "$R" -d "$so" | grep -E 'NEEDED|SONAME' >&2 || true
done
stamp_set pyside "$PYSIDE_VERSION"
