#!/usr/bin/env bash
# Xerces-C: XML parser used by FreeCAD's core.
# No network access, messages compiled in, transcoding through bionic's wide-char functions.
source "$(dirname "$0")/../scripts/env.sh"
src=$(fetch xerces "$XERCES_URL" "${XERCES_SHA256:-}")
cmake_build xerces "$XERCES_VERSION" "$src" \
  -Dnetwork=OFF -Dtranscoder=iconv -Dmessage-loader=inmemory -Dthreads=ON
