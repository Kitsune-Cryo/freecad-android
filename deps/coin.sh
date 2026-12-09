#!/usr/bin/env bash
# Coin3D: Open Inventor scene graph used for FreeCAD's 3D view.
# Linked against gl4es' libGL; no GLX on Android, so the GLX backend is off.
source "$(dirname "$0")/../scripts/env.sh"
src=$(fetch coin "$COIN_URL" "${COIN_SHA256:-}")
cmake_build coin "$COIN_VERSION" "$src" \
  -DCOIN_BUILD_TESTS=OFF -DCOIN_BUILD_DOCUMENTATION=OFF \
  -DCOIN_BUILD_GLX=OFF -DCOIN_BUILD_EGL=ON \
  -DCOIN_THREADSAFE=ON -DHAVE_SOUND=OFF -DCOIN_VERBOSE=ON \
  -DUSE_EXTERNAL_EXPAT=OFF -DFONTCONFIG_RUNTIME_LINKING=OFF -DFREETYPE_RUNTIME_LINKING=OFF \
  -DOpenGL_GL_PREFERENCE=LEGACY \
  -DOPENGL_gl_LIBRARY="$PREFIX/lib/libGL.so" \
  -DOPENGL_INCLUDE_DIR="$PREFIX/include"
