#!/usr/bin/env bash
# OpenCASCADE: FreeCAD's geometry kernel.
# Draw (Tcl/Tk test harness) is disabled; visualization uses GLES2 like OCCT's own Android builds.
source "$(dirname "$0")/../scripts/env.sh"
src=$(fetch occt "$OCCT_URL" "${OCCT_SHA256:-}")

# FreeType 2.13.3 changed FT_Outline::tags from char* to unsigned char*.
# OCCT 7.8.1 still assigns it to const char*; cast it (same bytes, upstreamable fix).
sed -i 's|const char\* aTags      = &anOutline->tags\[aStartIndex\];|const char* aTags      = reinterpret_cast<const char*>(\&anOutline->tags[aStartIndex]);|' \
  "$src/src/StdPrs/StdPrs_BRepFont.cxx"
cmake_build occt "$OCCT_VERSION" "$src" \
  -DINSTALL_DIR="$PREFIX" \
  -DINSTALL_DIR_LAYOUT=Unix \
  -DBUILD_LIBRARY_TYPE=Shared \
  -DBUILD_MODULE_Draw=OFF \
  -DBUILD_DOC_Overview=OFF \
  -DBUILD_SAMPLES_QT=OFF \
  -DUSE_TK=OFF \
  -DUSE_XLIB=OFF \
  -DUSE_OPENGL=OFF \
  -DUSE_GLES2=ON \
  -DUSE_FREETYPE=ON \
  -DUSE_FREEIMAGE=OFF \
  -DUSE_RAPIDJSON=OFF \
  -DUSE_TBB=OFF \
  -DUSE_VTK=OFF \
  -D3RDPARTY_DIR="$PREFIX" \
  -D3RDPARTY_FREETYPE_DIR="$PREFIX" \
  -D3RDPARTY_FREETYPE_INCLUDE_DIR_ft2build="$PREFIX/include/freetype2" \
  -D3RDPARTY_FREETYPE_INCLUDE_DIR_freetype2="$PREFIX/include/freetype2" \
  -D3RDPARTY_FREETYPE_LIBRARY="$PREFIX/lib/libfreetype.so" \
  -D3RDPARTY_FREETYPE_LIBRARY_DIR="$PREFIX/lib"
