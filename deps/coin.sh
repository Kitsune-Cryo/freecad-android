#!/usr/bin/env bash
# Coin3D: Open Inventor scene graph used for FreeCAD's 3D view.
# Linked against gl4es' libGL for the desktop GL API, and Android's EGL for contexts.
source "$(dirname "$0")/../scripts/env.sh"
src=$(fetch_git coin "$COIN_GIT" "$COIN_VERSION")
git ls-remote --tags --refs "$COIN_GIT" | tail -5 >&2 || true
cmake_build coin "$COIN_VERSION" "$src" \
  -DCOIN_BUILD_TESTS=OFF -DCOIN_BUILD_DOCUMENTATION=OFF \
  -DCOIN_BUILD_GLX=OFF -DCOIN_BUILD_EGL=ON \
  -DCOIN_THREADSAFE=ON -DHAVE_SOUND=OFF -DCOIN_VERBOSE=ON \
  -DUSE_EXTERNAL_EXPAT=OFF -DFONTCONFIG_RUNTIME_LINKING=OFF -DFREETYPE_RUNTIME_LINKING=OFF \
  -DOpenGL_GL_PREFERENCE=LEGACY \
  -DOPENGL_gl_LIBRARY="$PREFIX/lib/libGL.so" \
  -DOPENGL_INCLUDE_DIR="$PREFIX/include"
