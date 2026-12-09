#!/usr/bin/env bash
# fmt: string formatting library.
source "$(dirname "$0")/../scripts/env.sh"
src=$(fetch fmt "$FMT_URL" "${FMT_SHA256:-}")
cmake_build fmt "$FMT_VERSION" "$src" \
  -DFMT_DOC=OFF -DFMT_TEST=OFF -DFMT_INSTALL=ON
