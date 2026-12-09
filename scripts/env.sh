# shellcheck shell=bash
# Common toolchain settings. Source this file, do not execute it.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
export ROOT

ANDROID_NDK_ROOT="${ANDROID_NDK_ROOT:-${ANDROID_NDK_LATEST_HOME:-${ANDROID_NDK_HOME:-}}}"
if [[ -z "$ANDROID_NDK_ROOT" || ! -f "$ANDROID_NDK_ROOT/build/cmake/android.toolchain.cmake" ]]; then
  echo "error: set ANDROID_NDK_ROOT to an Android NDK (r26 or newer)" >&2
  exit 1
fi
export ANDROID_NDK_ROOT

export ABI="${ABI:-arm64-v8a}"
export API="${API:-29}"
export JOBS="${JOBS:-$(nproc)}"

export SRC_DIR="$ROOT/build/src"
export WORK_DIR="$ROOT/build/work"
export PREFIX="$ROOT/build/prefix/$ABI"
mkdir -p "$SRC_DIR" "$WORK_DIR" "$PREFIX"

# shellcheck source=../deps/versions.env
source "$ROOT/deps/versions.env"

TOOLCHAIN_FILE="$ANDROID_NDK_ROOT/build/cmake/android.toolchain.cmake"
export TOOLCHAIN_FILE

# Every CMake recipe uses these arguments so all libraries agree on ABI, API, STL and prefix.
CMAKE_ANDROID=(
  -G Ninja
  -DCMAKE_TOOLCHAIN_FILE="$TOOLCHAIN_FILE"
  -DANDROID_ABI="$ABI"
  -DANDROID_PLATFORM="android-$API"
  -DANDROID_STL=c++_shared
  -DCMAKE_BUILD_TYPE=Release
  -DCMAKE_INSTALL_PREFIX="$PREFIX"
  -DCMAKE_PREFIX_PATH="$PREFIX"
  -DCMAKE_FIND_ROOT_PATH="$PREFIX"
  -DBUILD_SHARED_LIBS=ON
  -DCMAKE_POSITION_INDEPENDENT_CODE=ON
)


log() { printf '\n\033[1;34m==> %s\033[0m\n' "$*"; }

# stamp <name>: true if the recipe already ran with the same version string
# The stamp also records a hash of the recipe file, so editing a recipe rebuilds it.
recipe_hash() { sha256sum "$ROOT/deps/$1.sh" | cut -c1-12; }
stamp_ok() { [[ -f "$PREFIX/.stamps/$1" && "$(cat "$PREFIX/.stamps/$1")" == "$2-$(recipe_hash "$1")" ]]; }
stamp_set() { mkdir -p "$PREFIX/.stamps"; printf '%s' "$2-$(recipe_hash "$1")" > "$PREFIX/.stamps/$1"; }

# shellcheck source=fetch.sh
source "$ROOT/scripts/fetch.sh"

# cmake_build <name> <version> <source dir> [extra cmake args...]
# Configures, builds and installs a CMake project into $PREFIX, once per version.
cmake_build() {
  local name="$1" version="$2" src="$3"; shift 3
  if stamp_ok "$name" "$version"; then
    log "$name $version already installed, skipping"
    return 0
  fi
  log "Building $name $version for $ABI (API $API)"
  local bdir="$WORK_DIR/$name"
  rm -rf "$bdir"
  cmake -S "$src" -B "$bdir" "${CMAKE_ANDROID[@]}" "$@"
  cmake --build "$bdir" -j "$JOBS" -- -k 0
  cmake --install "$bdir"
  stamp_set "$name" "$version"
}
