#!/usr/bin/env bash
# FreeCAD, phase 4a: the core without GUI (Base, App) and the modules of a first tablet build:
# Material, Part, Sketcher, PartDesign. Everything else is off (Spreadsheet needs Draft in 26.x).
source "$(dirname "$0")/../scripts/env.sh"
source "$ROOT/scripts/install-qt.sh"

tag="${FREECAD_VERSION:-}"
if [[ -z "$tag" ]]; then
  tag=$(git ls-remote --tags --refs "$FREECAD_GIT" | grep -oE 'refs/tags/[0-9]+\.[0-9]+(\.[0-9]+)?$' \
        | sed 's|refs/tags/||' | sort -V | tail -1)
fi
echo "note: FreeCAD tag $tag" >&2
if stamp_ok freecad "$tag"; then log "freecad $tag already installed, skipping"; exit 0; fi
src=$(fetch_git freecad "$FREECAD_GIT" "$tag")

# The build runs Python scripts on the host (code generators) and links the Android libpython.
HOSTPY=$(command -v python3.14 || command -v python3)
PYSER="${PYTHON_SERIES:-3.14}"

OFF=(ADDONMGR ASSEMBLY BIM CAM DRAFT FEM FLAT_MESH HELP IMPORT INSPECTION MESH MESH_PART MEASURE
     OPENSCAD PLOT POINTS REVERSEENGINEERING ROBOT SHOW START SURFACE TECHDRAW TEST TUX WEB
     JTREADER TEMPLATE MATERIAL_EXTERNAL SPREADSHEET)
ON=(MATERIAL PART PART_DESIGN SKETCHER)
mods=()
for m in "${OFF[@]}"; do mods+=("-DBUILD_$m=OFF"); done
for m in "${ON[@]}"; do mods+=("-DBUILD_$m=ON"); done

# FreeCAD asks rcc for zstd compression; Qt for Android's rcc adds --no-zstd, and rcc refuses both.
# Use zlib instead (same result, slightly larger resources).
grep -rlE --include='*.cmake' --include='CMakeLists.txt' 'compress-algo[ =]+zstd' "$src" | while read -r f; do
  echo "note: rcc zstd -> zlib in ${f#$src/}" >&2
  sed -i -E 's/(compress-algo[ =]+)zstd/\1zlib/g' "$f"
done

# FreeCAD links -lpthread on Unix; on Android pthreads live in libc. An empty stub satisfies the linker.
stub="$WORK_DIR/stubs"
mkdir -p "$stub"
"$ANDROID_NDK_ROOT/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-ar" rc "$stub/libpthread.a"

log "Building FreeCAD $tag (no GUI) for $ABI"
bdir="$WORK_DIR/freecad"
mkdir -p "$bdir"
cmake -S "$src" -B "$bdir" "${CMAKE_ANDROID[@]}" \
  -DCMAKE_INSTALL_PREFIX="$PREFIX/freecad" \
  -DCMAKE_PREFIX_PATH="$PREFIX;$QT_ANDROID" \
  -DCMAKE_FIND_ROOT_PATH="$PREFIX;$QT_ANDROID" \
  -DQT_HOST_PATH="$QT_HOST" \
  -DBUILD_GUI=OFF \
  -DCMAKE_SHARED_LINKER_FLAGS="-L$stub" \
  -DCMAKE_MODULE_LINKER_FLAGS="-L$stub" \
  -DCMAKE_EXE_LINKER_FLAGS="-L$stub" \
  -DCMAKE_PROJECT_INCLUDE="$ROOT/patches/freecad/project-include.cmake" \
  -DENABLE_DEVELOPER_TESTS=OFF \
  -DFREECAD_CHECK_PIVY=OFF \
  -DFREECAD_USE_FREETYPE=OFF \
  -DFREECAD_VERSION_INCLUDE_GIT=OFF \
  -DINSTALL_TO_SITEPACKAGES=OFF \
  -DBUILD_DYNAMIC_LINK_PYTHON=ON \
  "${mods[@]}" \
  -DPython3_EXECUTABLE="$HOSTPY" \
  -DPython3_INCLUDE_DIR="$PREFIX/include/python$PYSER" \
  -DPython3_LIBRARY="$PREFIX/lib/libpython$PYSER.so" \
  -DPYTHON_EXECUTABLE="$HOSTPY" \
  -DPYTHON_INCLUDE_DIR="$PREFIX/include/python$PYSER" \
  -DPYTHON_LIBRARY="$PREFIX/lib/libpython$PYSER.so" \
  -DXercesC_INCLUDE_DIR="$PREFIX/include" \
  -DXercesC_LIBRARY="$PREFIX/lib/libxerces-c.so" \
  -DEIGEN3_INCLUDE_DIR="$PREFIX/include/eigen3" \
  -DOCC_INCLUDE_DIR="$PREFIX/include/opencascade" \
  -DOCC_LIBRARY_DIR="$PREFIX/lib" \
  -DOpenCASCADE_DIR="$PREFIX/lib/cmake/opencascade" \
  -DICU_ROOT="$PREFIX" \
  -DICU_INCLUDE_DIR="$PREFIX/include" \
  -DICU_UC_LIBRARY_RELEASE="$PREFIX/lib/libicuuc.so" \
  -DICU_I18N_LIBRARY_RELEASE="$PREFIX/lib/libicui18n.so" \
  -DICU_DATA_LIBRARY_RELEASE="$PREFIX/lib/libicudata.so"
cmake --build "$bdir" -j "$JOBS" -- -k 0
cmake --install "$bdir"
stamp_set freecad "$tag"
