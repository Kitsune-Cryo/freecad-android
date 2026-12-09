#!/usr/bin/env bash
# FreeType: font rendering, needed by OpenCASCADE (text, Font_FontMgr) and Coin3D.
# zlib comes from the NDK; the other optional codecs are disabled.
source "$(dirname "$0")/../scripts/env.sh"
src=$(fetch freetype "$FREETYPE_URL" "${FREETYPE_SHA256:-}")
cmake_build freetype "$FREETYPE_VERSION" "$src" \
  -DFT_DISABLE_BZIP2=ON -DFT_DISABLE_PNG=ON -DFT_DISABLE_HARFBUZZ=ON -DFT_DISABLE_BROTLI=ON
