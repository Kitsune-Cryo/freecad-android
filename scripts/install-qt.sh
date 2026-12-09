#!/usr/bin/env bash
# Installs Qt for Android (arm64) and the matching desktop Qt (host tools) with aqtinstall,
# into build/qt. Prints nothing else; sets QT_ANDROID and QT_HOST when sourced.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
QT_VERSION="${QT_VERSION:-6.12.1}"
QT_ROOT="$ROOT/build/qt"
if [[ ! -d "$QT_ROOT/$QT_VERSION/android_arm64_v8a" || ! -d "$QT_ROOT/$QT_VERSION/gcc_64" ]]; then
  python3 -m pip install --quiet aqtinstall
  python3 -m aqt install-qt linux desktop "$QT_VERSION" linux_gcc_64 -O "$QT_ROOT"
  python3 -m aqt install-qt linux android "$QT_VERSION" android_arm64_v8a -O "$QT_ROOT"
fi
export QT_ANDROID="$QT_ROOT/$QT_VERSION/android_arm64_v8a"
export QT_HOST="$QT_ROOT/$QT_VERSION/gcc_64"
